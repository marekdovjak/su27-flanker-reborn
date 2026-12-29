#!/usr/bin/env python3
"""Puts an Android package (.apk) together with the SDK's own tools, without Gradle (build.md "Building for Android").

    python -I tools/android/package.py --manifest AndroidManifest.xml --java FOLDER [--java FOLDER]... [--res FOLDER]...
        --lib x86_64=libmain.so [--lib arm64-v8a=libmain.so]... --work FOLDER --out NAME.apk
        [--assets FOLDER] [--min 24] [--target 35] [--version-code N] [--version-name TEXT] [--key FILE] [--strip] [--debuggable]

The steps: aapt2 compiles the resources and links them with the manifest, javac and d8 make classes.dex of the Java
sources, the libraries go in uncompressed and aligned to a page of 16 KB (zipalign -P 16), apksigner signs. The key is
a file of this machine, never of the repository: --key, else REBORN_ANDROID_KEY, else one made for tests in --work.
ANDROID_HOME, ANDROID_NDK_HOME (only for --strip) and JAVA_HOME name the tools (tools/android/common.sh sets them).
"""
import argparse
import os
import pathlib
import shutil
import subprocess
import sys
import zipfile


def newest(folder, pattern, needs):
    """The newest folder of the SDK that matches and holds the file `needs`."""
    def version(path):
        digits = path.name.replace("android-", "").split(".")
        return [int(part) if part.isdigit() else 0 for part in digits]
    found = [path for path in folder.glob(pattern) if (path / needs).exists()]
    if not found:
        sys.exit(f"{folder}: no {pattern} with {needs}")
    return max(found, key=version)


def run(*command):
    command = [str(part) for part in command]
    result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=600)
    if result.returncode != 0:
        sys.exit(f"{' '.join(command)}\nended with {result.returncode}:\n{result.stdout}")
    return result.stdout


def main():
    parser = argparse.ArgumentParser(description="Puts an Android package together without Gradle.")
    parser.add_argument("--manifest", required=True, type=pathlib.Path)
    parser.add_argument("--java", action="append", default=[], type=pathlib.Path)
    parser.add_argument("--res", action="append", default=[], type=pathlib.Path)
    parser.add_argument("--assets", type=pathlib.Path, help="its files as they are, under assets/")
    parser.add_argument("--lib", action="append", default=[], metavar="ABI=FILE")
    parser.add_argument("--work", required=True, type=pathlib.Path)
    parser.add_argument("--out", required=True, type=pathlib.Path)
    parser.add_argument("--min", default=24, type=int)
    parser.add_argument("--target", default=35, type=int)
    parser.add_argument("--version-code", default=1, type=int)
    parser.add_argument("--version-name", default="1.0")
    parser.add_argument("--key", default=os.environ.get("REBORN_ANDROID_KEY"))
    parser.add_argument("--strip", action="store_true", help="the libraries without their symbols")
    parser.add_argument("--debuggable", action="store_true", help="for a debugger and for tests, never for a player")
    args = parser.parse_args()

    windows = os.name == "nt"
    exe, bat = (".exe", ".bat") if windows else ("", "")
    sdk = pathlib.Path(os.environ["ANDROID_HOME"])
    java = pathlib.Path(os.environ["JAVA_HOME"]) / "bin"
    tools = newest(sdk / "build-tools", "*", "aapt2" + exe)
    android = newest(sdk / "platforms", "android-*", "android.jar") / "android.jar"

    work = args.work
    if work.exists():
        for name in ("res", "gen", "classes", "dex", "lib"):
            shutil.rmtree(work / name, ignore_errors=True)
    for name in ("res", "gen", "classes", "dex", "lib"):
        (work / name).mkdir(parents=True, exist_ok=True)

    # The resources and the manifest.
    compiled = []
    for number, folder in enumerate(args.res):
        archive = work / "res" / f"{number}.zip"
        run(tools / ("aapt2" + exe), "compile", "--dir", folder, "-o", archive)
        compiled.append(archive)
    unaligned = work / "unaligned.apk"
    run(tools / ("aapt2" + exe), "link", "-I", android, "--manifest", args.manifest, "--java", work / "gen",
        "--min-sdk-version", args.min, "--target-sdk-version", args.target, "--version-code", args.version_code,
        "--version-name", args.version_name, *(["--debug-mode"] if args.debuggable else []),
        *(["-A", args.assets] if args.assets else []), "-o", unaligned,
        *compiled)

    # The Java sources: SDL's, the program's own, and the resources' numbers (R.java).
    sources = [path for folder in [*args.java, work / "gen"] for path in sorted(folder.rglob("*.java"))]
    if sources:
        run(java / ("javac" + exe), "-nowarn", "-Xlint:-options", "-encoding", "utf-8", "-source", "8", "-target", "8",
            "-bootclasspath", android, "-d", work / "classes", *sources)
        jar = work / "classes.jar"
        run(java / ("jar" + exe), "cf", jar, "-C", work / "classes", ".")
        run(tools / ("d8" + bat), "--release", "--lib", android, "--min-api", args.min, "--output", work / "dex", jar)

    # The code and the libraries. A library lies uncompressed in the package, so that the system maps it from there.
    with zipfile.ZipFile(unaligned, "a") as package:
        for dex in sorted((work / "dex").glob("*.dex")):
            package.write(dex, dex.name, zipfile.ZIP_DEFLATED)
        for entry in args.lib:
            abi, _, file = entry.partition("=")
            library = pathlib.Path(file)
            if args.strip:
                host = "windows-x86_64" if windows else ("darwin-x86_64" if sys.platform == "darwin" else "linux-x86_64")
                strip = (pathlib.Path(os.environ["ANDROID_NDK_HOME"]) / "toolchains/llvm/prebuilt" / host / "bin" /
                         ("llvm-strip" + exe))
                stripped = work / "lib" / f"{abi}-{library.name}"
                run(strip, "--strip-unneeded", "-o", stripped, library)
                package.write(stripped, f"lib/{abi}/{library.name}", zipfile.ZIP_STORED)
            else:
                package.write(library, f"lib/{abi}/{library.name}", zipfile.ZIP_STORED)

    aligned = work / "aligned.apk"
    run(tools / ("zipalign" + exe), "-f", "-P", "16", "4", unaligned, aligned)

    key = pathlib.Path(args.key) if args.key else work / "test.keystore"
    if not args.key and not key.exists():
        run(java / ("keytool" + exe), "-genkeypair", "-keystore", key, "-storepass", "android", "-keypass", "android",
            "-alias", "test", "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000", "-dname", "CN=Test")
    password = os.environ.get("REBORN_ANDROID_KEY_PASSWORD", "android")
    signed = subprocess.run([str(tools / ("apksigner" + bat)), "sign", "--ks", str(key), "--ks-pass",
                             "env:REBORN_KEY_PASS", "--out", str(args.out), str(aligned)],
                            env={**os.environ, "REBORN_KEY_PASS": password}, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, timeout=120)
    if signed.returncode != 0:
        sys.exit(f"apksigner ended with {signed.returncode}:\n{signed.stdout}")
    print(f"{args.out}: {args.out.stat().st_size} bytes, "
          f"{', '.join(entry.partition('=')[0] for entry in args.lib)}, {tools.name}, {android.parent.name}")


if __name__ == "__main__":
    main()

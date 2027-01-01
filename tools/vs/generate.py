#!/usr/bin/env python3
"""Writes the Visual Studio solution vs/Su27FlankerReborn.slnx and its projects from CMake's own model of the build, and
the two for the phones, vs/android/ and vs/symbian/.

CMake stays the build of record (.claude/docs/build.md "A Visual Studio solution"). This configures the presets
windows-msvc-x64 and windows-msvc-x86 into build/vs-cmake/<arch> with a File API query (codemodel v2), reads every
target of this project, its sources, compiler settings and libraries, and writes a .vcxproj and .filters per target,
the third party's projects and the solution. Every path in the output is relative; the two local folders of the tests
(REBORN_GAME_DIR, REBORN_TRACES_DIR) become MSBuild properties of vs/local.props. A compiler or linker flag it does
not know, or an absolute path in what it writes, stops it.

The phones' solutions have one project each, which starts this project's own scripts (their Android.props and
Symbian.props, by hand) and lists the sources: Android's from the same model, Symbian's from
tests/symbian/build-gcc14.cmd. Neither needs its phone's tools here.

Run from anywhere on Windows with Visual Studio installed:
    python tools/vs/generate.py            configure both presets and write vs/
    python tools/vs/generate.py --reuse    write vs/ from the last configure (no CMake run)
"""

import argparse
import os
import re
import subprocess
import sys
import tarfile
import uuid
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
VS = ROOT / "vs"
CMAKE_BUILD = ROOT / "build" / "vs-cmake"
SOLUTION = "Su27FlankerReborn.slnx"

ARCHES = {"x64": ("x64", "windows-msvc-x64", "msvc.cmd"), "x86": ("Win32", "windows-msvc-x86", "msvc-x86.cmd")}
PLATFORMS = ["x64", "Win32"]

# The CMake cache variables that carry a local folder: configured with a placeholder, written as an MSBuild property.
PLACEHOLDERS = {
    "REBORN_GAME_DIR": ("C:/RebornGameDirPlaceholder", "RebornGameDir"),
    "REBORN_TRACES_DIR": ("C:/RebornTracesDirPlaceholder", "RebornTracesDir"),
}

# The third party's CMake targets this project links, by the project that builds them here.
THIRD_PARTY_TARGETS = {"SDL3-static": "SDL3"}
# Include folders of the third party's CMake build that the VS build does without (the source archive has the file).
THIRD_PARTY_DROPPED_INCLUDES = ["_deps/sdl3-build/include-revision"]

NAMESPACE = uuid.UUID("5d0b6f0e-3c1a-4c8e-9a57-2f9b1f6c2b27")
FETCH_PROJECT = "third_party"
START_UP = "reborn"

TIMEOUT_CONFIGURE = 900


class GenerateError(Exception):
    pass


def guid(name):
    return "{" + str(uuid.uuid5(NAMESPACE, name)).upper() + "}"


def xml_escape(text):
    """Text of an element (attributes here never hold a quote)."""
    return text.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def win(path):
    return str(path).replace("/", "\\")


# ---------------------------------------------------------------------------------------------------------------------
# CMake: configure and read the codemodel


def configure(arch):
    platform, preset, script = ARCHES[arch]
    build = CMAKE_BUILD / arch
    query = build / ".cmake" / "api" / "v1" / "query"
    query.mkdir(parents=True, exist_ok=True)
    (query / "codemodel-v2").touch()
    # Fresh: over a cache of another compiler CMake throws the preset's settings away (the configurations among them).
    command = ["cmd", "/c", str(ROOT / "tools" / script), "cmake", "--fresh", "--preset", preset, "-B", str(build),
               "-DREBORN_WARNINGS_AS_ERRORS=ON"]
    command += [f"-D{name}={value}" for name, (value, _) in PLACEHOLDERS.items()]
    print(f"generate: configuring {preset} into build/vs-cmake/{arch}", flush=True)
    try:
        result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, timeout=TIMEOUT_CONFIGURE)
    except subprocess.TimeoutExpired:
        raise GenerateError(f"the configure of {preset} took longer than {TIMEOUT_CONFIGURE} s")
    if result.returncode != 0:
        sys.stderr.write(result.stdout + result.stderr)
        raise GenerateError(f"the configure of {preset} failed")


def read_json(path):
    import json
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def read_codemodel(arch):
    reply = CMAKE_BUILD / arch / ".cmake" / "api" / "v1" / "reply"
    indexes = sorted(reply.glob("index-*.json"))
    if not indexes:
        raise GenerateError(f"no File API reply in {reply}: run without --reuse")
    index = read_json(indexes[-1])
    codemodel = None
    for obj in index["objects"]:
        if obj["kind"] == "codemodel" and obj["version"]["major"] == 2:
            codemodel = read_json(reply / obj["jsonFile"])
    if codemodel is None:
        raise GenerateError(f"no codemodel v2 in {reply}")
    source = Path(codemodel["paths"]["source"]).resolve()
    if source != ROOT:
        raise GenerateError(f"build/vs-cmake/{arch} was configured from {source}, not this repository")
    model = {}
    for configuration in codemodel["configurations"]:
        config = configuration["name"]
        for entry in configuration["targets"]:
            target = read_json(reply / entry["jsonFile"])
            model.setdefault(target["name"], {})[config] = target
        for entry in configuration.get("abstractTargets", []):
            target = read_json(reply / entry["jsonFile"])
            model.setdefault(target["name"], {})[config] = target
    return model


# ---------------------------------------------------------------------------------------------------------------------
# Paths


class Paths:
    """Maps the absolute paths of a configure to the solution's relative forms."""

    def __init__(self, arch, third_party_folders):
        self.arch = arch
        self.build = (CMAKE_BUILD / arch).resolve()
        self.third_party_folders = third_party_folders  # FetchContent name (lower case) -> folder in build/vs/third_party

    def property_path(self, path):
        """A folder as an MSBuild property value: $(RebornRoot)... or $(RebornThirdPartyDir)...; None: dropped."""
        p = Path(path).resolve()
        try:
            rel = p.relative_to(self.build)
        except ValueError:
            rel = None
        if rel is not None:
            rel_text = rel.as_posix()
            if rel_text in THIRD_PARTY_DROPPED_INCLUDES:
                return None
            match = re.match(r"_deps/([a-z0-9_]+)-src(/.*)?$", rel_text)
            if match and match.group(1) in self.third_party_folders:
                rest = (match.group(2) or "").lstrip("/")
                return "$(RebornThirdPartyDir)" + win(self.third_party_folders[match.group(1)] + ("/" + rest if rest else ""))
            raise GenerateError(f"a folder of the CMake build the solution cannot name: {path}")
        try:
            rel = p.relative_to(ROOT)
        except ValueError:
            raise GenerateError(f"a folder outside the repository: {path}")
        return "$(RebornRoot)" + win(rel.as_posix())


# ---------------------------------------------------------------------------------------------------------------------
# Flags


def map_compile_flags(fragments):
    """The compiler's flags of a compile group -> (ClCompile settings, defines). Unknown: an error."""
    settings = {
        "Optimization": "Disabled",
        "InlineFunctionExpansion": "Default",
        "BasicRuntimeChecks": "Default",
        "DebugInformationFormat": "None",
        "WarningLevel": "Level1",
        "ConformanceMode": "false",
        "ExceptionHandling": "false",
        "TreatWarningAsError": "false",
        "LanguageStandard": "Default",
        "FloatingPointModel": "Precise",
        "SupportJustMyCode": "false",
    }
    options = []
    defines = []
    table = {
        "/Ob0": ("InlineFunctionExpansion", "Disabled"),
        "/Ob1": ("InlineFunctionExpansion", "OnlyExplicitInline"),
        "/Ob2": ("InlineFunctionExpansion", "AnySuitable"),
        "/Od": ("Optimization", "Disabled"),
        "/O1": ("Optimization", "MinSpace"),
        "/O2": ("Optimization", "MaxSpeed"),
        "/RTC1": ("BasicRuntimeChecks", "EnableFastChecks"),
        "/std:c++17": ("LanguageStandard", "stdcpp17"),
        "/std:c++20": ("LanguageStandard", "stdcpp20"),
        "/MT": ("RuntimeLibrary", "MultiThreaded"),
        "/MTd": ("RuntimeLibrary", "MultiThreadedDebug"),
        "/MD": ("RuntimeLibrary", "MultiThreadedDLL"),
        "/MDd": ("RuntimeLibrary", "MultiThreadedDebugDLL"),
        "/Zi": ("DebugInformationFormat", "ProgramDatabase"),
        "/Z7": ("DebugInformationFormat", "OldStyle"),
        "/W1": ("WarningLevel", "Level1"),
        "/W2": ("WarningLevel", "Level2"),
        "/W3": ("WarningLevel", "Level3"),
        "/W4": ("WarningLevel", "Level4"),
        "/permissive-": ("ConformanceMode", "true"),
        "/fp:precise": ("FloatingPointModel", "Precise"),
        "/fp:strict": ("FloatingPointModel", "Strict"),
        "/EHsc": ("ExceptionHandling", "Sync"),
        "/EHs-c-": ("ExceptionHandling", "false"),
        "/GR-": ("RuntimeTypeInfo", "false"),
        "/GR": ("RuntimeTypeInfo", "true"),
        "/WX": ("TreatWarningAsError", "true"),
    }
    passed_on = {"/utf-8", "/Zc:__cplusplus", "/Zc:preprocessor"}
    for fragment in fragments:
        for token in fragment.split():
            flag = "/" + token[1:] if token.startswith("-") else token
            if flag.startswith("/D") and len(flag) > 2:
                defines.append(flag[2:])
            elif flag in table:
                key, value = table[flag]
                settings[key] = value
            elif flag in passed_on:
                options.append(flag)
            else:
                raise GenerateError(f"a compiler flag the generator does not know: {token}")
    if "RuntimeLibrary" not in settings:
        raise GenerateError("a compile group without a run-time library flag")
    if options:
        settings["AdditionalOptions"] = " ".join(options) + " %(AdditionalOptions)"
    return settings, defines


def map_masm_flags(fragments):
    settings = {}
    for fragment in fragments:
        for token in fragment.split():
            if token == "/safeseh":
                settings["UseSafeExceptionHandlers"] = "true"
            else:
                raise GenerateError(f"an assembler flag the generator does not know: {token}")
    return settings


def map_resource_flags(fragments):
    """The resource compiler's flags: only defines, which it gives back."""
    defines = []
    for fragment in fragments:
        for token in fragment.split():
            if token[:2] in ("-D", "/D") and len(token) > 2:
                defines.append(token[2:])
            else:
                raise GenerateError(f"a resource compiler's flag the generator does not know: {token}")
    return defines


def map_link(link, platform):
    """The link line -> (Link settings, properties, system libraries, CMake target libraries)."""
    settings = {"GenerateDebugInformation": "false", "SubSystem": "Console"}
    properties = {"LinkIncremental": "false"}
    libraries = []
    compile_tokens = re.compile(r"^[/-](D\S+|Ob[0-2]|Od|O[12]|RTC1|MTd?|MDd?|Zi|Z7)$")
    machines = {"x64": "/machine:x64", "Win32": "/machine:x86"}
    for fragment in link["commandFragments"]:
        role, text = fragment["role"], fragment["fragment"]
        if role == "flags":
            for token in text.split():
                if compile_tokens.match(token):
                    continue  # the compiler's flags CMake keeps on the link line; link.exe ignores them
                lower = token.lower()
                if lower.startswith("/machine:"):
                    if lower != machines[platform]:
                        raise GenerateError(f"{token} in a {platform} build")
                elif lower == "/debug":
                    settings["GenerateDebugInformation"] = "true"
                elif lower == "/incremental":
                    properties["LinkIncremental"] = "true"
                elif lower == "/incremental:no":
                    properties["LinkIncremental"] = "false"
                elif lower == "/largeaddressaware":
                    settings["LargeAddressAware"] = "true"
                elif lower == "/subsystem:console":
                    settings["SubSystem"] = "Console"
                elif lower == "/subsystem:windows":
                    settings["SubSystem"] = "Windows"
                else:
                    raise GenerateError(f"a linker flag the generator does not know: {token}")
        elif role == "libraries":
            for token in text.split():
                if re.fullmatch(r"[A-Za-z0-9_]+\.lib", token):
                    if token.lower() not in [x.lower() for x in libraries]:
                        libraries.append(token)
                elif token.lower().endswith(".lib"):
                    pass  # a library of a CMake target: a project reference
                else:
                    raise GenerateError(f"a library on the link line the generator does not know: {token}")
        else:
            raise GenerateError(f"a part of the link line the generator does not know: {role} {text}")
    return settings, properties, libraries


def map_archive(archive, platform):
    machines = {"x64": "/machine:x64", "Win32": "/machine:x86"}
    for fragment in (archive or {}).get("commandFragments", []):
        for token in fragment["fragment"].split():
            if token.lower() != machines[platform]:
                raise GenerateError(f"a librarian flag the generator does not know: {token}")


# ---------------------------------------------------------------------------------------------------------------------
# The project's targets


class Target:
    def __init__(self, name):
        self.name = name
        self.type = None
        self.source_dir = None
        self.builds = {}  # (config, platform) -> CMake target json
        self.paths = {}  # platform -> Paths

    @property
    def platforms(self):
        return [p for p in PLATFORMS if any(k[1] == p for k in self.builds)]

    @property
    def configs(self):
        return sorted({k[0] for k in self.builds})


def collect_targets(models, paths):
    targets = {}
    for arch, model in models.items():
        platform = ARCHES[arch][0]
        for name, by_config in model.items():
            for config, target in by_config.items():
                source_dir = target["paths"]["source"]
                if source_dir.startswith("build/") or source_dir == "third_party" or target["type"] == "UTILITY":
                    continue  # the third party's own targets
                t = targets.setdefault(name, Target(name))
                if t.type and t.type != target["type"]:
                    raise GenerateError(f"{name}: a {t.type} in one build, a {target['type']} in another")
                t.type = target["type"]
                t.source_dir = source_dir
                t.builds[(config, platform)] = target
                t.paths[platform] = paths[arch]
    for t in targets.values():
        if t.type not in ("EXECUTABLE", "STATIC_LIBRARY", "INTERFACE_LIBRARY"):
            raise GenerateError(f"{t.name}: a target of type {t.type} the generator does not know")
    return targets


def project_dir(name):
    return VS / name


def relative_from_project(repo_path):
    """A repository path as written in a project two folders below the root (vs/<project>/)."""
    return "..\\..\\" + win(repo_path)


def condition(config, platform):
    return f"'$(Configuration)|$(Platform)'=='{config}|{platform}'"


class Defines:
    """Splits defines into plain ones and those that carry a local folder (written only when the property is set)."""

    @staticmethod
    def split(defines):
        plain, local = [], []
        for d in defines:
            for name, (placeholder, prop) in PLACEHOLDERS.items():
                if placeholder in d:
                    local.append((prop, d.replace(placeholder, f"$({prop}Slashes)")))
                    break
            else:
                plain.append(d)
        return plain, local


def target_settings(t):
    """Per (config, platform): the project-wide ClCompile settings, defines, includes; per source its extra defines."""
    result = {}
    for (config, platform), target in t.builds.items():
        paths = t.paths[platform]
        cxx = [g for g in target.get("compileGroups", []) if g["language"] == "CXX"]
        others = [g for g in target.get("compileGroups", []) if g["language"] not in ("CXX", "ASM_MASM", "RC")]
        if others:
            raise GenerateError(f"{t.name}: sources of a language the generator does not know: {others[0]['language']}")
        if not cxx:
            result[(config, platform)] = None
            continue
        fragments = [x["fragment"] for x in cxx[0].get("compileCommandFragments", [])]
        includes = [x["path"] for x in cxx[0].get("includes", [])]
        for g in cxx[1:]:
            if [x["fragment"] for x in g.get("compileCommandFragments", [])] != fragments:
                raise GenerateError(f"{t.name}: sources with different compiler flags")
            if [x["path"] for x in g.get("includes", [])] != includes:
                raise GenerateError(f"{t.name}: sources with different include folders")
        settings, flag_defines = map_compile_flags(fragments)
        group_defines = [[x["define"] for x in g.get("defines", [])] for g in cxx]
        common = [d for d in group_defines[0] if all(d in gd for gd in group_defines)]
        include_props = [p for p in (paths.property_path(i) for i in includes) if p is not None]
        per_source = {}
        for g, gd in zip(cxx, group_defines):
            extra = [d for d in gd if d not in common]
            for index in g["sourceIndexes"]:
                per_source[target["sources"][index]["path"]] = extra
        masm = {}
        for g in target.get("compileGroups", []):
            if g["language"] == "ASM_MASM":
                fragments_asm = [x["fragment"] for x in g.get("compileCommandFragments", [])]
                for index in g["sourceIndexes"]:
                    masm[target["sources"][index]["path"]] = map_masm_flags(fragments_asm)
        resources = {}
        for g in target.get("compileGroups", []):
            if g["language"] == "RC":
                fragments_rc = [x["fragment"] for x in g.get("compileCommandFragments", [])]
                for index in g["sourceIndexes"]:
                    resources[target["sources"][index]["path"]] = (map_resource_flags(fragments_rc)
                                                                   + [x["define"] for x in g.get("defines", [])])
        result[(config, platform)] = {
            "settings": settings,
            "defines": flag_defines + common,
            "includes": include_props,
            "per_source": per_source,
            "masm": masm,
            "resources": resources,
        }
    return result


def target_sources(t):
    """Every source of every build, in order, with the platforms it is built for."""
    order = []
    built = {}
    for (config, platform), target in t.builds.items():
        for s in target.get("sources", []):
            path = s["path"]
            if Path(path).is_absolute() or path.startswith(".."):
                raise GenerateError(f"{t.name}: a source outside the repository: {path}")
            if path not in built:
                order.append(path)
                built[path] = set()
            built[path].add(platform)
    if t.type == "INTERFACE_LIBRARY":
        folder = ROOT / t.source_dir
        for header in sorted(folder.rglob("*")):
            if header.suffix in (".h", ".hpp", ".inl") and header.is_file():
                path = header.relative_to(ROOT).as_posix()
                if path not in built:
                    order.append(path)
                    built[path] = set(t.platforms)
    cmake_lists = f"{t.source_dir}/CMakeLists.txt"
    if (ROOT / cmake_lists).is_file() and cmake_lists not in built:
        order.append(cmake_lists)
        built[cmake_lists] = set(t.platforms)
    return order, built


def item_kind(path):
    suffix = Path(path).suffix.lower()
    if suffix in (".cpp", ".cc", ".cxx", ".c"):
        return "ClCompile"
    if suffix in (".h", ".hpp", ".inl"):
        return "ClInclude"
    if suffix == ".asm":
        return "MASM"
    if suffix == ".rc":
        return "ResourceCompile"
    if suffix == ".manifest":
        return "Manifest"
    return "None"


def link_references(t, targets, only_platform=None):
    """The projects an executable links (CMake's dependencies, all of them: MSBuild does not pass them on)."""
    refs = []
    for (config, platform), target in t.builds.items():
        if only_platform and platform != only_platform:
            continue
        for dep in target.get("dependencies", []):
            name = dep["id"].split("::")[0]
            if name in targets:
                ref = name
            elif name in THIRD_PARTY_TARGETS:
                ref = THIRD_PARTY_TARGETS[name]
            else:
                continue  # a utility of the third party's build (no output to link)
            if ref not in refs:
                refs.append(ref)
    return sorted(refs, key=str.lower)  # CMake's order changes from one configure to the next


# ---------------------------------------------------------------------------------------------------------------------
# Writing


def write_text(path, text, written):
    path.parent.mkdir(parents=True, exist_ok=True)
    data = text.replace("\r\n", "\n").replace("\n", "\r\n")
    check_relative(path, data)
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(data)
    written.append(path)


ABSOLUTE = re.compile(r"(?<![A-Za-z0-9_$])[A-Za-z]:[\\/]|\\\\[A-Za-z]")


def check_relative(path, text):
    for needle in [str(ROOT), ROOT.as_posix(), str(Path.home())] + [p for p, _ in PLACEHOLDERS.values()]:
        if needle.lower() in text.lower():
            raise GenerateError(f"{path.relative_to(ROOT)}: an absolute path in the output ({needle})")
    for number, line in enumerate(text.splitlines(), 1):
        if "http://" in line or "https://" in line:
            line = re.sub(r"https?://\S+", "", line)
        if ABSOLUTE.search(line):
            raise GenerateError(f"{path.relative_to(ROOT)}:{number}: an absolute path in the output: {line.strip()}")


def project_header(name, platforms, configs, configuration_type, keyword="Win32Proj"):
    lines = ['<?xml version="1.0" encoding="utf-8"?>',
             "<!-- Generated by tools/vs/generate.py from CMake's build: do not edit, regenerate. -->",
             '<Project DefaultTargets="Build" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">',
             '  <ItemGroup Label="ProjectConfigurations">']
    for config in configs:
        for platform in platforms:
            lines += [f'    <ProjectConfiguration Include="{config}|{platform}">',
                      f"      <Configuration>{config}</Configuration>",
                      f"      <Platform>{platform}</Platform>",
                      "    </ProjectConfiguration>"]
    lines += ["  </ItemGroup>",
              '  <PropertyGroup Label="Globals">',
              f"    <ProjectGuid>{guid(name)}</ProjectGuid>",
              f"    <ProjectName>{name}</ProjectName>",
              f"    <RootNamespace>{re.sub(r'[^A-Za-z0-9_]', '_', name)}</RootNamespace>",
              f"    <Keyword>{keyword}</Keyword>",
              "    <WindowsTargetPlatformVersion>10.0</WindowsTargetPlatformVersion>",
              "  </PropertyGroup>",
              '  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.Default.props" />',
              '  <Import Project="$(MSBuildThisFileDirectory)..\\Reborn.props" />',
              '  <PropertyGroup Label="Configuration">',
              f"    <ConfigurationType>{configuration_type}</ConfigurationType>",
              "    <UseDebugLibraries>false</UseDebugLibraries>",
              "    <CharacterSet>NotSet</CharacterSet>",
              "  </PropertyGroup>",
              '  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.props" />']
    return lines


def settings_lines(tag, settings, indent="      "):
    return [f"{indent}<{key}>{xml_escape(value)}</{key}>" for key, value in settings.items()]


def define_lines(defines, indent="      "):
    plain, local = Defines.split(defines)
    lines = [f"{indent}<PreprocessorDefinitions>{xml_escape(';'.join(plain + ['%(PreprocessorDefinitions)']))}"
             f"</PreprocessorDefinitions>"]
    for prop, define in local:
        lines.append(f"{indent}<PreprocessorDefinitions Condition=\"'$({prop})'!=''\">"
                     f"{xml_escape(define)};%(PreprocessorDefinitions)</PreprocessorDefinitions>")
    return lines


def write_target(t, targets, written):
    settings = target_settings(t)
    sources, built = target_sources(t)
    platforms, configs = t.platforms, t.configs
    kinds = {"EXECUTABLE": "Application", "STATIC_LIBRARY": "StaticLibrary", "INTERFACE_LIBRARY": "Utility"}
    has_masm = any(item_kind(s) == "MASM" for s in sources)
    lines = project_header(t.name, platforms, configs, kinds[t.type])
    lines.append('  <ImportGroup Label="ExtensionSettings">')
    if has_masm:
        lines.append('    <Import Project="$(VCTargetsPath)\\BuildCustomizations\\masm.props" />')
    lines.append("  </ImportGroup>")

    links = {}
    for config in configs:
        for platform in platforms:
            target = t.builds.get((config, platform))
            if target is None:
                raise GenerateError(f"{t.name}: built in {platform} but not in {config}")
            s = settings.get((config, platform))
            if t.type == "EXECUTABLE":
                links[(config, platform)] = map_link(target["link"], platform)
            elif t.type == "STATIC_LIBRARY":
                map_archive(target.get("archive"), platform)
            if t.type == "EXECUTABLE":
                lines.append(f"  <PropertyGroup Condition=\"{condition(config, platform)}\">")
                lines += settings_lines("", links[(config, platform)][1], "    ")
                lines.append("  </PropertyGroup>")
            if s is None:
                continue
            lines.append(f"  <ItemDefinitionGroup Condition=\"{condition(config, platform)}\">")
            lines.append("    <ClCompile>")
            lines += settings_lines("ClCompile", s["settings"])
            lines += define_lines(s["defines"])
            lines.append("      <AdditionalIncludeDirectories>"
                         + xml_escape(";".join(s["includes"] + ["%(AdditionalIncludeDirectories)"]))
                         + "</AdditionalIncludeDirectories>")
            lines.append("      <MultiProcessorCompilation>true</MultiProcessorCompilation>")
            lines.append("    </ClCompile>")
            if t.type == "EXECUTABLE":
                link_settings, _, libraries = links[(config, platform)]
                lines.append("    <Link>")
                lines += settings_lines("Link", link_settings)
                lines.append(f"      <AdditionalDependencies>{';'.join(libraries)}</AdditionalDependencies>")
                lines.append("    </Link>")
            lines.append("    <ProjectReference>")
            lines.append("      <LinkLibraryDependencies>"
                         + ("true" if t.type == "EXECUTABLE" else "false") + "</LinkLibraryDependencies>")
            lines.append("    </ProjectReference>")
            lines.append("  </ItemDefinitionGroup>")

    # The sources: those of one platform only are left out of the other's build; their own defines and options.
    names = {}
    for path in sources:
        if item_kind(path) in ("ClCompile", "MASM"):
            names.setdefault(Path(path).stem.lower(), []).append(path)
    lines.append("  <ItemGroup>")
    for path in sources:
        kind = item_kind(path)
        children = []
        for platform in platforms:
            if platform not in built[path] and kind in ("ClCompile", "MASM", "ResourceCompile", "Manifest", "None"):
                children.append(f"      <ExcludedFromBuild Condition=\"'$(Platform)'=='{platform}'\">true"
                                f"</ExcludedFromBuild>")
        if kind == "ClCompile":
            if len(names[Path(path).stem.lower()]) > 1:
                folder = win(str(Path(path).parent.as_posix()).replace("/", "_"))
                children.append(f"      <ObjectFileName>$(IntDir){folder}\\</ObjectFileName>")
            extras = {}
            for config in configs:
                for platform in sorted(built[path]):
                    s = settings.get((config, platform))
                    extras[condition(config, platform)] = s["per_source"].get(path, []) if s else []
            if len({tuple(e) for e in extras.values()}) == 1:
                extras = {"": next(iter(extras.values()))}  # the same in every build: no condition
            for c, extra in extras.items():
                plain, local = Defines.split(extra)
                if plain:
                    attr = f' Condition="{c}"' if c else ""
                    children.append(f"      <PreprocessorDefinitions{attr}>"
                                    f"{xml_escape(';'.join(plain))};%(PreprocessorDefinitions)"
                                    f"</PreprocessorDefinitions>")
                for prop, define in local:
                    local_condition = (c + " And " if c else "") + f"'$({prop})'!=''"
                    children.append(f"      <PreprocessorDefinitions Condition=\"{local_condition}\">"
                                    f"{xml_escape(define)};%(PreprocessorDefinitions)</PreprocessorDefinitions>")
        if kind == "MASM":
            for config in configs:
                for platform in sorted(built[path]):
                    s = settings.get((config, platform))
                    for key, value in (s["masm"].get(path, {}) if s else {}).items():
                        children.append(f"      <{key} Condition=\"{condition(config, platform)}\">{value}</{key}>")
        if kind == "ResourceCompile":
            for config in configs:
                for platform in sorted(built[path]):
                    s = settings.get((config, platform))
                    defines = s["resources"].get(path, []) if s else []
                    children.append(f"      <PreprocessorDefinitions Condition=\"{condition(config, platform)}\">"
                                    f"{xml_escape(';'.join(defines))};%(PreprocessorDefinitions)"
                                    f"</PreprocessorDefinitions>")
        include = relative_from_project(path)
        if children:
            lines.append(f'    <{kind} Include="{include}">')
            lines += children
            lines.append(f"    </{kind}>")
        else:
            lines.append(f'    <{kind} Include="{include}" />')
    lines.append("  </ItemGroup>")

    refs = [FETCH_PROJECT] + (link_references(t, targets) if t.type == "EXECUTABLE" else [])
    lines.append("  <ItemGroup>")
    for ref in refs:
        ref_platforms = [p for p in platforms if ref == FETCH_PROJECT or ref in link_references(t, targets, p)]
        attr = ""
        if ref_platforms != platforms:
            attr = " Condition=\"" + " Or ".join(f"'$(Platform)'=='{p}'" for p in ref_platforms) + "\""
        lines += [f'    <ProjectReference Include="..\\{ref}\\{ref}.vcxproj"{attr}>',
                  f"      <Project>{guid(ref)}</Project>"]
        if ref == FETCH_PROJECT:
            lines += ["      <ReferenceOutputAssembly>false</ReferenceOutputAssembly>",
                      "      <LinkLibraryDependencies>false</LinkLibraryDependencies>"]
        lines.append("    </ProjectReference>")
    lines.append("  </ItemGroup>")
    lines.append('  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.targets" />')
    lines.append('  <ImportGroup Label="ExtensionTargets">')
    if has_masm:
        lines.append('    <Import Project="$(VCTargetsPath)\\BuildCustomizations\\masm.targets" />')
    lines.append("  </ImportGroup>")
    lines.append("</Project>")
    write_text(project_dir(t.name) / f"{t.name}.vcxproj", "\n".join(lines) + "\n", written)
    write_filters(t.name, [(item_kind(p), relative_from_project(p), str(Path(p).parent.as_posix())) for p in sources],
                  written)


def write_filters(name, items, written, folder_out=None):
    folders = set()
    for _, _, folder in items:
        parts = folder.split("/")
        for i in range(1, len(parts) + 1):
            folders.add("\\".join(parts[:i]))
    lines = ['<?xml version="1.0" encoding="utf-8"?>',
             '<Project ToolsVersion="4.0" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">',
             "  <ItemGroup>"]
    for folder in sorted(folders):
        lines += [f'    <Filter Include="{xml_escape(folder)}">',
                  f"      <UniqueIdentifier>{guid(name + '/' + folder)}</UniqueIdentifier>",
                  "    </Filter>"]
    lines.append("  </ItemGroup>")
    lines.append("  <ItemGroup>")
    for kind, include, folder in items:
        lines += [f'    <{kind} Include="{xml_escape(include)}">',
                  f"      <Filter>{xml_escape(win(folder))}</Filter>",
                  f"    </{kind}>"]
    lines.append("  </ItemGroup>")
    lines.append("</Project>")
    write_text((folder_out or project_dir(name)) / f"{name}.vcxproj.filters", "\n".join(lines) + "\n", written)


# ---------------------------------------------------------------------------------------------------------------------
# The third party


def read_pins():
    """FetchContent_Declare(<name> URL <url> URL_HASH SHA256=<hash>) of third_party/CMakeLists.txt."""
    text = (ROOT / "third_party" / "CMakeLists.txt").read_text(encoding="utf-8")
    pins = []
    for match in re.finditer(r"FetchContent_Declare\(\s*(\w+)(.*?)\)", text, re.S):
        name, body = match.group(1), match.group(2)
        url = re.search(r"\bURL\s+(\S+)", body)
        sha = re.search(r"\bURL_HASH\s+SHA256=([0-9a-fA-F]{64})", body)
        if not url or not sha:
            raise GenerateError(f"third_party/CMakeLists.txt: {name} without URL and URL_HASH SHA256")
        pins.append({"name": name, "url": url.group(1), "sha256": sha.group(1).lower()})
    if not pins:
        raise GenerateError("third_party/CMakeLists.txt: no FetchContent_Declare")
    return pins


def archive_folder(pin):
    """The archive's top folder, from the copy CMake downloaded and checked."""
    lower = pin["name"].lower()
    file_name = pin["url"].rsplit("/", 1)[1]
    for arch in ARCHES:
        archive = CMAKE_BUILD / arch / "_deps" / f"{lower}-subbuild" / f"{lower}-populate-prefix" / "src" / file_name
        if archive.is_file():
            with tarfile.open(archive) as tar:
                tops = {m.name.split("/")[0] for m in tar.getmembers() if m.name and m.name != "."}
            if len(tops) != 1:
                raise GenerateError(f"{file_name}: not one top folder ({sorted(tops)})")
            return tops.pop(), file_name
    raise GenerateError(f"{pin['name']}: its archive is not in build/vs-cmake (configure first)")


def write_fetch_project(pins, written):
    lines = project_header(FETCH_PROJECT, PLATFORMS, ["Debug", "Release"], "Utility")
    lines += ["  <PropertyGroup>",
              "    <DisableFastUpToDateCheck>true</DisableFastUpToDateCheck>",
              "    <RebornDownloadDir>$(RebornThirdPartyDir)downloads\\</RebornDownloadDir>",
              "  </PropertyGroup>",
              "  <ItemGroup>",
              '    <None Include="..\\..\\third_party\\CMakeLists.txt" />',
              '    <None Include="..\\..\\third_party\\README.md" />',
              "  </ItemGroup>",
              '  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.targets" />',
              "  <!-- Each archive downloaded, its SHA-256 checked and unpacked once (the stamp names the hash). -->",
              '  <Target Name="RebornFetchThirdParty" BeforeTargets="PrepareForBuild">']
    for pin in pins:
        stamp = f"$(RebornThirdPartyDir){pin['folder']}.{pin['sha256'][:16]}.stamp"
        archive = f"$(RebornDownloadDir){pin['file']}"
        guard = f"!Exists('{stamp}')"
        lines += [f"    <!-- {pin['name']} -->",
                  f'    <Message Importance="high" Text="third_party: {pin["name"]} {pin["file"]}" Condition="{guard}" />',
                  f'    <DownloadFile SourceUrl="{pin["url"]}" DestinationFolder="$(RebornDownloadDir)"'
                  f' DestinationFileName="{pin["file"]}" Condition="{guard}" />',
                  f'    <VerifyFileHash File="{archive}" Algorithm="SHA256" Hash="{pin["sha256"]}" Condition="{guard}" />',
                  f'    <RemoveDir Directories="$(RebornThirdPartyDir){pin["folder"]}" Condition="{guard}" />',
                  f'    <Exec Command="&quot;$(SystemRoot)\\System32\\tar.exe&quot; -xzf &quot;{archive}&quot;'
                  f' -C &quot;$(RebornThirdPartyDir.TrimEnd(\'\\\'))&quot;" Condition="{guard}" />',
                  f'    <WriteLinesToFile File="{stamp}" Lines="{pin["sha256"]}" Overwrite="true" Condition="{guard}" />']
    lines += ["  </Target>",
              '  <Target Name="RebornMakeThirdPartyDir" BeforeTargets="RebornFetchThirdParty">',
              '    <MakeDir Directories="$(RebornDownloadDir)" />',
              "  </Target>",
              "</Project>"]
    write_text(project_dir(FETCH_PROJECT) / f"{FETCH_PROJECT}.vcxproj", "\n".join(lines) + "\n", written)
    write_filters(FETCH_PROJECT, [("None", "..\\..\\third_party\\CMakeLists.txt", "third_party"),
                                  ("None", "..\\..\\third_party\\README.md", "third_party")], written)


SDL_CLCOMPILE_KEPT = {"AdditionalOptions", "Optimization", "AdditionalIncludeDirectories", "PreprocessorDefinitions",
                      "BufferSecurityCheck", "EnableEnhancedInstructionSet", "WarningLevel", "DebugInformationFormat",
                      "InlineFunctionExpansion", "PrecompiledHeader", "PrecompiledHeaderFile",
                      "MultiProcessorCompilation", "RuntimeLibrary", "DisableSpecificWarnings",
                      "PrecompiledHeaderOutputFile"}
SDL_CLCOMPILE_DROPPED = {"AdditionalUsingDirectories"}
MSBUILD_NS = "{http://schemas.microsoft.com/developer/msbuild/2003}"


def write_sdl_project(folder, platforms, written):
    """SDL3 as a static library (/MT) from the sources and settings of SDL's own VisualC/SDL/SDL.vcxproj."""
    source = CMAKE_BUILD / "x64" / "_deps" / "sdl3-src"
    project = ET.parse(source / "VisualC" / "SDL" / "SDL.vcxproj").getroot()
    sdl_dir = f"$(RebornThirdPartyDir){folder}\\"

    def rewrite(text):
        text = text.replace("$(ProjectDir)/../../", sdl_dir).replace("$(ProjectDir)\\..\\..\\", sdl_dir)
        return text.replace("/", "\\") if "$(RebornThirdPartyDir)" in text else text

    vendor = []
    props = source / "VisualC" / "SDL" / "Directory.Build.props"
    if props.is_file():
        for element in ET.parse(props).getroot().iter(MSBUILD_NS + "PreprocessorDefinitions"):
            vendor += [d for d in element.text.split(";") if d and not d.startswith("%(")]

    include_path = {}
    for group in project.findall(MSBUILD_NS + "PropertyGroup"):
        for element in group.findall(MSBUILD_NS + "IncludePath"):
            include_path[group.get("Condition")] = rewrite(element.text)

    settings = {}
    for group in project.findall(MSBUILD_NS + "ItemDefinitionGroup"):
        cond = group.get("Condition") or ""
        match = re.fullmatch(r"'\$\(Configuration\)\|\$\(Platform\)'=='(\w+)\|(\w+)'", cond)
        if not match:
            continue
        compile_element = group.find(MSBUILD_NS + "ClCompile")
        values = {}
        for child in compile_element:
            key = child.tag.replace(MSBUILD_NS, "")
            if key in SDL_CLCOMPILE_DROPPED:
                continue
            if key not in SDL_CLCOMPILE_KEPT:
                raise GenerateError(f"SDL.vcxproj: a compiler setting the generator does not know: {key}")
            text = rewrite(child.text or "")
            if key == "PreprocessorDefinitions":
                defines = [d for d in text.split(";") if d and d != "DLL_EXPORT" and not d.startswith("%(")]
                text = ";".join(defines + ["SDL_STATIC_LIB"] + vendor + ["%(PreprocessorDefinitions)"])
            values[key] = text
        settings[(match.group(1), match.group(2))] = values

    items = []
    for group in project.findall(MSBUILD_NS + "ItemGroup"):
        for element in group:
            kind = element.tag.replace(MSBUILD_NS, "")
            if kind not in ("ClCompile", "ClInclude"):
                continue
            include = element.get("Include")
            if not include.startswith("..\\..\\"):
                raise GenerateError(f"SDL.vcxproj: a source outside its tree: {include}")
            rel = include[len("..\\..\\"):]
            children = []
            for child in element:
                key = child.tag.replace(MSBUILD_NS, "")
                if key not in ("PrecompiledHeader", "PrecompiledHeaderOutputFile"):
                    raise GenerateError(f"SDL.vcxproj: a source's setting the generator does not know: {key}")
                children.append((key, child.get("Condition"), child.text))
            items.append((kind, rel, children))

    configs = ["Debug", "Release"]
    lines = project_header("SDL3", platforms, configs, "StaticLibrary")
    lines += ['  <ImportGroup Label="ExtensionSettings">', "  </ImportGroup>"]
    for config in configs:
        for platform in platforms:
            cond = condition(config, platform)
            if cond not in include_path or (config, platform) not in settings:
                raise GenerateError(f"SDL.vcxproj: no settings for {config}|{platform}")
            lines += [f'  <PropertyGroup Condition="{cond}">',
                      f"    <IncludePath>{xml_escape(include_path[cond])}</IncludePath>",
                      "  </PropertyGroup>",
                      f'  <ItemDefinitionGroup Condition="{cond}">',
                      "    <ClCompile>"]
            lines += settings_lines("ClCompile", settings[(config, platform)])
            lines += ["    </ClCompile>", "  </ItemDefinitionGroup>"]
    lines.append("  <ItemGroup>")
    platform_conditions = {condition(c, p) for c in configs for p in platforms}
    filter_items = []
    for kind, rel, children in items:
        include = sdl_dir + rel
        kept = [(k, c, v) for k, c, v in children if c in platform_conditions or c is None]
        if kept:
            lines.append(f'    <{kind} Include="{include}">')
            for key, cond, value in kept:
                attr = f' Condition="{cond}"' if cond else ""
                lines.append(f"      <{key}{attr}>{xml_escape(value or '')}</{key}>")
            lines.append(f"    </{kind}>")
        else:
            lines.append(f'    <{kind} Include="{include}" />')
        filter_items.append((kind, include, str(Path(rel.replace("\\", "/")).parent.as_posix())))
    lines.append("  </ItemGroup>")
    lines += ["  <ItemGroup>",
              f'    <ProjectReference Include="..\\{FETCH_PROJECT}\\{FETCH_PROJECT}.vcxproj">',
              f"      <Project>{guid(FETCH_PROJECT)}</Project>",
              "      <ReferenceOutputAssembly>false</ReferenceOutputAssembly>",
              "      <LinkLibraryDependencies>false</LinkLibraryDependencies>",
              "    </ProjectReference>",
              "  </ItemGroup>",
              '  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.targets" />',
              "</Project>"]
    write_text(project_dir("SDL3") / "SDL3.vcxproj", "\n".join(lines) + "\n", written)
    write_filters("SDL3", filter_items, written)


# ---------------------------------------------------------------------------------------------------------------------
# The solution


def solution_folder(t):
    if t.name == START_UP:
        return ""
    top = t.source_dir.split("/")[0]
    return {"src": "/libraries/", "tools": "/tools/", "tests": "/tests/"}.get(top, "/other/")


def write_solution(targets, sdl_platforms, written):
    # Visual Studio 2026's own form of the file, so that opening and saving it in VS changes nothing: the attributes
    # Path, DefaultStartup, Id (the project's GUID, lower case, without braces); the solution's x86 maps to a project's
    # Win32 by itself, so only a project without Win32 has its platforms written (x64 for every solution platform, not
    # built for x86); no BuildType lines (Debug and Release are VS's default).
    def project_lines(name, platforms, indent, extra=""):
        head = f'{indent}<Project Path="{name}/{name}.vcxproj"{extra} Id="{guid(name)[1:-1].lower()}"'
        if "Win32" in platforms:
            return [head + " />"]
        return [head + ">",
                f'{indent}  <Platform Project="x64" />',
                f'{indent}  <Build Solution="*|x86" Project="false" />',
                f"{indent}</Project>"]

    lines = ["<!-- Generated by tools/vs/generate.py from CMake's build: do not edit, regenerate"
             " (.claude/docs/build.md \"A Visual Studio solution\"). -->",
             "<Solution>",
             "  <Configurations>",
             '    <Platform Name="x64" />',
             '    <Platform Name="x86" />',
             "  </Configurations>"]
    folders = {}
    for t in sorted(targets.values(), key=lambda x: x.name):
        folders.setdefault(solution_folder(t), []).append(t)
    for t in folders.pop("", []):
        lines += project_lines(t.name, t.platforms, "  ", ' DefaultStartup="true"')
    for folder in sorted(folders):
        lines.append(f'  <Folder Name="{folder}">')
        for t in folders[folder]:
            lines += project_lines(t.name, t.platforms, "    ")
        lines.append("  </Folder>")
    lines.append('  <Folder Name="/third_party/">')
    lines += project_lines("SDL3", sdl_platforms, "    ")
    lines += project_lines(FETCH_PROJECT, PLATFORMS, "    ")
    lines.append("  </Folder>")
    lines += ['  <Folder Name="/solution/">',
              '    <File Path="Reborn.props" />',
              '    <File Path="local.props.example" />',
              '    <File Path="../tools/vs/generate.py" />',
              "  </Folder>",
              "</Solution>"]
    write_text(VS / SOLUTION, "\n".join(lines) + "\n", written)


# ---------------------------------------------------------------------------------------------------------------------
# The phones


PHONES = {
    "android": ("Su27FlankerRebornAndroid", "Android.props",
                ["Debug Emulator", "Release Emulator", "Debug Device", "Release Device"]),
    "symbian": ("Su27FlankerRebornSymbian", "Symbian.props", ["Debug", "Release"]),
}


def files_of(patterns):
    """Repository paths of the files that match, in an order of their own; build output and caches are in none."""
    return sorted({f.relative_to(ROOT).as_posix() for p in patterns for f in ROOT.glob(p) if f.is_file()})


def android_sources(targets):
    """The application's sources: those of every library and of the program in src/, but Windows' own resources."""
    found = set()
    for t in targets.values():
        if t.source_dir.split("/")[0] == "src":
            found.update(s for s in target_sources(t)[0] if s.startswith("src/") and "/windows/" not in s)
    return sorted(found) + files_of(["src/app/android/**/*.java", "src/app/android/**/*.xml", "tools/android/*.*",
                                     "tools/vs/run-android.sh"])


def symbian_sources():
    """The player's sources: build-gcc14.cmd's lists but the tests and the headless program, and their headers."""
    text = (ROOT / "tests" / "symbian" / "build-gcc14.cmd").read_text(encoding="utf-8")
    names = [n for m in re.finditer(r"^for %%f in \((.*?)\) do \($", text, re.M) for n in m.group(1).split()]
    names += re.findall(r"^call :(?:compile|symbian) ([^%\s]+)", text, re.M)
    places = {"player": "tools/symbian/player", "shared": "tools/symbian/shared", "src": "src"}
    sources = set()
    for name in names:
        top, rest = name.replace("\\", "/").split("/", 1)
        if top in places:
            path = f"{places[top]}/{rest}.cpp"
            if not (ROOT / path).is_file():
                raise GenerateError(f"tests/symbian/build-gcc14.cmd: no such source: {path}")
            sources.add(path)
    if not any(s.startswith("tools/") for s in sources) or not any(s.startswith("src/") for s in sources):
        raise GenerateError("tests/symbian/build-gcc14.cmd: its lists of sources not found")
    folders = {str(Path(s).parent.as_posix()) for s in sources} - {"src/app"}
    headers = files_of([f"{f}/*.h" for f in sorted(folders | {"src/core"})] + ["src/app/VirtualJoystick.h"])
    return sorted(sources | set(headers)) + files_of([
        "tests/symbian/build-gcc14.cmd", "tools/symbian/compile-changed.py", "tools/symbian/player/*.sh",
        "tools/symbian/coda/*.py", "tools/vs/run-symbian.ps1"])


def symbian_parts(sources):
    """Those of the player's sources that build-gcc14.cmd compiles with the SDK's headers, gcce.h first."""
    text = (ROOT / "tests" / "symbian" / "build-gcc14.cmd").read_text(encoding="utf-8")
    names = " ".join(re.findall(r"^call :symbian ([^%\s]+)", text, re.M)
                     + re.findall(r"^for %%f in \((.*?)\) do \(\n\s*call :symbian ", text, re.M))
    parts = {s for s in sources if s.endswith(".cpp") and s.startswith("tools/symbian/")
             and s[len("tools/symbian/"):-len(".cpp")].replace("/", "\\") in names.split()}
    if not parts:
        raise GenerateError("tests/symbian/build-gcc14.cmd: its Symbian parts not found")
    return parts


def phone_item(source, sdk_parts):
    item = f'    <{item_kind(source)} Include="{relative_from_project(source)}"'
    if source not in sdk_parts:
        return [item + " />"]
    return [item + ">",
            "      <AdditionalIncludeDirectories>$(RebornSdkFolders);%(AdditionalIncludeDirectories)"
            "</AdditionalIncludeDirectories>",
            "      <ForcedIncludeFiles>$(RebornSdkFirst)</ForcedIncludeFiles>",
            f"    </{item_kind(source)}>"]


def write_phone(folder, sources, written, sdk_parts=frozenset()):
    name, props, configs = PHONES[folder]
    version = re.search(r"^project\(Su27FlankerReborn VERSION (\S+)", (ROOT / "CMakeLists.txt").read_text(encoding="utf-8"),
                        re.M).group(1)
    lines = project_header(name, ["x64"], configs, "Makefile")
    lines += ["  <PropertyGroup>",
              f"    <RebornVersion>{version}</RebornVersion>",
              "  </PropertyGroup>",
              f'  <Import Project="$(MSBuildThisFileDirectory){props}" />',
              "  <ItemGroup>"]
    lines += [line for s in sources for line in phone_item(s, sdk_parts)]
    lines += ["  </ItemGroup>",
              '  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.targets" />',
              "</Project>"]
    write_text(VS / folder / f"{name}.vcxproj", "\n".join(lines) + "\n", written)
    write_filters(name, [(item_kind(s), relative_from_project(s), str(Path(s).parent.as_posix())) for s in sources],
                  written, VS / folder)

    lines = ["<!-- Generated by tools/vs/generate.py: do not edit, regenerate"
             f" (.claude/docs/build.md \"A Visual Studio solution for {folder.capitalize()}\"). -->",
             "<Solution>",
             "  <Configurations>"]
    if configs != ["Debug", "Release"]:  # those two are Visual Studio's default
        lines += [f'    <BuildType Name="{c}" />' for c in configs]
    lines += ['    <Platform Name="x64" />',
              "  </Configurations>",
              '  <Folder Name="/solution/">',
              f'    <File Path="{props}" />',
              '    <File Path="../local.props.example" />',
              '    <File Path="../Reborn.props" />',
              "  </Folder>",
              f'  <Project Path="{name}.vcxproj" DefaultStartup="true" Id="{guid(name)[1:-1].lower()}" />',
              "</Solution>"]
    write_text(VS / folder / f"{name}.slnx", "\n".join(lines) + "\n", written)


# ---------------------------------------------------------------------------------------------------------------------


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--reuse", action="store_true", help="write vs/ from the last configure, without CMake")
    args = parser.parse_args()
    if os.name != "nt":
        raise GenerateError("the solution is generated on Windows (Visual Studio's CMake and compiler)")

    if not args.reuse:
        for arch in ARCHES:
            configure(arch)

    pins = read_pins()
    for pin in pins:
        pin["folder"], pin["file"] = archive_folder(pin)
    third_party_folders = {pin["name"].lower(): pin["folder"] for pin in pins}

    models = {arch: read_codemodel(arch) for arch in ARCHES}
    paths = {arch: Paths(arch, third_party_folders) for arch in ARCHES}
    targets = collect_targets(models, paths)
    if START_UP not in targets:
        raise GenerateError(f"no target {START_UP} in the x64 build")

    written = []
    for t in targets.values():
        write_target(t, targets, written)
    sdl_platforms = [p for p in PLATFORMS
                     if any("SDL3" in link_references(t, targets, p)
                            for t in targets.values() if t.type == "EXECUTABLE")]
    sdl_pin = next(p for p in pins if p["name"].lower() == "sdl3")
    write_sdl_project(sdl_pin["folder"], sdl_platforms, written)
    write_fetch_project(pins, written)
    write_solution(targets, sdl_platforms, written)
    write_phone("android", android_sources(targets), written)
    player = symbian_sources()
    write_phone("symbian", player, written, symbian_parts(player))

    # Projects of targets that are gone.
    current = {t for t in targets} | {"SDL3", FETCH_PROJECT}
    for folder in VS.iterdir():
        if folder.is_dir() and folder.name not in current and folder.name not in PHONES:
            files = list(folder.iterdir())
            if files and all(f.name.endswith((".vcxproj", ".vcxproj.filters")) for f in files):
                for f in files:
                    f.unlink()
                folder.rmdir()
                print(f"generate: removed vs/{folder.name}/ (no such target now)")
    print(f"generate: wrote {len(written)} files: vs/{SOLUTION} and {len(current)} projects, vs/android, vs/symbian")


if __name__ == "__main__":
    try:
        main()
    except GenerateError as error:
        sys.stderr.write(f"generate: {error}\n")
        sys.exit(1)

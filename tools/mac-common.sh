# What tools/check-mac.sh and tools/package-mac.sh share, read by them with `.` from the repository's root: the way to
# the Mac (setup.md "A Mac"), the tree and SDL3's archive sent there. $host is USER@HOST; REBORN_MAC_SSH more options
# for ssh ("-o HostKeyAlias=NAME" for a Mac reached by an address its key is not known by).
read -r -a ssh_options <<< "${REBORN_MAC_SSH:-}"
ssh_() { ssh -o BatchMode=yes -o ConnectTimeout=10 "${ssh_options[@]}" "$host" "$@"; }

# send_tree FOLDER: the repository's files (tracked and changed, not ignored) into ~/FOLDER on the Mac, made anew.
send_tree() {
    git ls-files -z --cached --others --exclude-standard | tar c --null -T - |
        ssh_ "rm -rf ~/$1 && mkdir -p ~/$1 && tar x -C ~/$1"
}

# send_sdl BUILD: SDL3's archive from this machine's own build to where CMake looks for it in ~/BUILD before it would
# download it (CMake checks its SHA-256 there). Without one here the Mac downloads it, as any first configure does.
send_sdl() {
    local name main archive there=$1/_deps/sdl3-subbuild/sdl3-populate-prefix/src
    name="$(sed -n 's|.*/\(SDL3-[0-9.]*\.tar\.gz\)$|\1|p' third_party/CMakeLists.txt | tr -d '\r')"
    main="$(dirname "$(git rev-parse --path-format=absolute --git-common-dir)")" # a worktree's main checkout
    for archive in {.,"$main"}/build/windows-msvc-x64/_deps/sdl3-subbuild/sdl3-populate-prefix/src/"$name"; do
        [ -f "$archive" ] || continue
        ssh_ "test -f ~/$there/$name" && return 0
        ssh_ "mkdir -p ~/$there && cat > ~/$there/$name.part && mv ~/$there/$name.part ~/$there/$name" < "$archive"
        return
    done
    echo "$name is not in this machine's build: the Mac downloads it"
}

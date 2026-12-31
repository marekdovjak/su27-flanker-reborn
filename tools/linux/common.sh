# What the scripts for Linux share, read by them with `.` from the repository's root, in WSL or on a Linux machine
# (.claude/docs/build.md "Building for Linux"): the container the program is built in, and SDL3's archive.

# Without the Windows folders WSL appends to PATH: CMake's find_program looks through every folder of PATH, and over
# /mnt/c each look takes seconds.
PATH="$(printf '%s' "$PATH" | tr ':' '\n' | grep -v '^/mnt/' | paste -sd: -)"
export PATH

# The container's image, made anew when its recipe changed.
linux_image() {
    local image
    image="reborn-linux:$(tr -d '\r' < tools/linux/Dockerfile | sha256sum | cut -c1-12)"
    docker image inspect "$image" > /dev/null 2>&1 ||
        tr -d '\r' < tools/linux/Dockerfile | docker build -q -t "$image" - > /dev/null || return 1
    echo "$image"
}

# in_container WORK [docker's options ...] -- COMMAND...: runs it in the container as this user, the repository
# read-only at its own path, WORK to write into.
in_container() {
    local work=$1 image options=()
    shift
    while [ "$1" != -- ]; do options+=("$1"); shift; done
    shift
    image="$(linux_image)" || { echo "the container's image cannot be made (docker)" >&2; return 1; }
    docker run --rm --init --user "$(id -u):$(id -g)" -e HOME=/tmp -v "$PWD:$PWD:ro" -v "$work:$work" -w "$work" \
        "${options[@]}" "$image" "$@"
}

# give_archives BUILD: SDL3's and doctest's archives from this machine's Windows build to where CMake looks for them
# before it would download them (it checks their SHA-256). Without them there CMake downloads them.
give_archives() {
    local main name there archive
    main="$(dirname "$(git -c safe.directory='*' rev-parse --path-format=absolute --git-common-dir)")" # a worktree's main checkout
    for name in sdl3 doctest; do
        there=$1/_deps/$name-subbuild/$name-populate-prefix/src
        for archive in {.,"$main"}/build/windows-msvc-x64/_deps/$name-subbuild/$name-populate-prefix/src/*.tar.gz; do
            [ -f "$archive" ] && [ ! -f "$there/${archive##*/}" ] || continue
            mkdir -p "$there" && cp "$archive" "$there/"
        done
    done
}

# check_sdl_parts LOG: SDL3 leaves out what it finds no headers for and only says so in the configure's output; a window
# or a sound missing would be found by a player.
check_sdl_parts() {
    local part
    for part in SDL_X11 SDL_WAYLAND SDL_OPENGL SDL_OPENGLES SDL_PULSEAUDIO SDL_PIPEWIRE SDL_ALSA SDL_LIBUDEV SDL_DBUS; do
        grep -Eq "^-- +$part +\\(Wanted: ON\\): ON" "$1" || { echo "SDL3 is built without $part" >&2; return 1; }
    done
}

#!/bin/bash

# Go to repository root
cd "$(dirname "$0")/.." || exit 2

TARGET='all'
ARCHITECTURE='x86'
CONFIG='debug'

for var in "$@"
do
    if [ "$var" == "debug" ] || [ "$var" == "release" ]; then
        CONFIG="$var"
    elif [ "$var" == "x86" ] || [ "$var" == "x64" ]; then
        ARCHITECTURE="$var"
    else
        TARGET="$var"
    fi
done

JOBS="${OAT_JOBS:-$(nproc)}"
if [ -z "${OAT_JOBS:-}" ] && [ -r /proc/meminfo ]; then
    MEM_AVAIL_KB=$(awk '/^MemAvailable:/ { print $2; exit }' /proc/meminfo)
    if [ -n "${MEM_AVAIL_KB}" ] && [ "${MEM_AVAIL_KB}" -gt 0 ]; then
        # Leave 1.5 GiB headroom for the host/desktop and budget ~1 GiB per C++23 compile job
        RESERVE_KB=1572864
        USABLE_KB=$(( MEM_AVAIL_KB - RESERVE_KB ))
        RAM_JOBS=$(( USABLE_KB / 1048576 ))
        [ "${RAM_JOBS}" -lt 1 ] && RAM_JOBS=1
        if [ "${RAM_JOBS}" -lt "${JOBS}" ]; then
            JOBS="${RAM_JOBS}"
        fi
    fi
fi

echo "Building config=${CONFIG} architecture=${ARCHITECTURE} target=${TARGET} jobs=${JOBS}"
MAKE_ARGS=()
if [ -z "${OAT_NO_CCACHE}" ]; then
    COMPILER_CACHE=''
    case "${CC:-}${CXX:-}" in
        *ccache*|*sccache*) ;; # compiler already wrapped
        *)
            if command -v sccache >/dev/null 2>&1; then
                COMPILER_CACHE='sccache'
            elif command -v ccache >/dev/null 2>&1; then
                COMPILER_CACHE='ccache'
            fi
            ;;
    esac
    if [ -n "${COMPILER_CACHE}" ]; then
        echo "Using compiler cache: ${COMPILER_CACHE}"
        # Premake only assigns CC/CXX when they are make defaults, so command line values win
        # Defaults match make's (cc, g++); premake-generated clang makefiles (--cc=clang) use clang/clang++
        DEFAULT_CC='cc'
        DEFAULT_CXX='g++'
        if grep -qsE '^\s*CC[[:space:]]*=[[:space:]]*clang' build/src/*/Makefile build/Makefile 2>/dev/null; then
            DEFAULT_CC='clang'
            DEFAULT_CXX='clang++'
        fi
        MAKE_ARGS+=("CC=${COMPILER_CACHE} ${CC:-${DEFAULT_CC}}" "CXX=${COMPILER_CACHE} ${CXX:-${DEFAULT_CXX}}")
    fi
fi

MAKE_PREFIX=()
if command -v choom >/dev/null 2>&1; then
    # Raise build OOM score so the kernel kills compilers before desktop/user apps under pressure
    MAKE_PREFIX=(choom -n +500 --)
fi

"${MAKE_PREFIX[@]}" make -C build -j"${JOBS}" config=${CONFIG}_${ARCHITECTURE} "${MAKE_ARGS[@]}" "${TARGET}"


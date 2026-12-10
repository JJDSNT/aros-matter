#!/bin/sh
# Build the upstream GCC 10.5 AROS C/C++ compiler and its two target runtimes.
set -eu

if [ "$#" -ne 5 ]; then
    echo "Usage: $0 AROS_SOURCE GCC_ARCHIVE DEVELOPER SEED_TOOLS NEW_WORK_DIR" >&2
    exit 2
fi

aros=$(realpath "$1")
archive=$(realpath "$2")
sdk=$(realpath "$3")
seed=$(realpath "$4")
work=$(realpath -m "$5")
base=79f9976d5b1ae5303d9dc292329456253b0acae1
digest=25109543fdf46f397c347b5d8b7a2c7e5694a5a51cce4b9c6e1ea8a71ca307c1

mkdir "$work"
printf '%s  %s\n' "$digest" "$archive" | sha256sum -c -
mkdir "$work/src" "$work/build" "$work/install"
tools="$work/install/x86_64-aros/bin"
mkdir -p "$tools"
for name in ar as collect-aros ld ld.bfd nm objcopy objdump ranlib readelf strip; do
    ln -s "$seed/x86_64-aros/bin/$name" "$tools/$name"
done

src="$work/src/gcc-10.5.0"
install="$work/install"
tar -xf "$archive" -C "$work/src"
git -C "$aros" show "$base:tools/crosstools/gnu/gcc-10.5.0-aros.diff" >"$work/gcc-master.diff"
patch -d "$src" -p1 --batch <"$work/gcc-master.diff" >"$work/master-patch.log" 2>&1

cd "$work/build"
export PATH="$seed:$PATH"
# These flags are for the Linux build tools and compiler executables.
export CFLAGS="${HOST_CFLAGS:--O0 -g0}" CXXFLAGS="${HOST_CXXFLAGS:--O0 -g0}"
export CFLAGS_FOR_TARGET=-mcmodel=large CXXFLAGS_FOR_TARGET=-mcmodel=large enable_libatomic=no
"$src/configure" --prefix="$install" --bindir="$install/bin" --target=x86_64-aros \
    --with-sysroot="$sdk" --with-native-system-header-dir=/include --with-dwarf2 \
    --enable-languages=c,c++ --enable-long-long --enable-version-specific-runtime-libs \
    --enable-frame-pointer --with-gmp="$seed" --with-mpfr="$seed" --with-mpc="$seed" \
    --with-isl="$seed" --disable-isl-version-check --disable-bootstrap \
    --disable-sjlj-exceptions --disable-tls --disable-plugins --disable-nls \
    --disable-libssp --disable-libstdcxx-pch --disable-build-with-cxx \
    --disable-build-poststage1-with-cxx --disable-libatomic \
    --with-target-cflags=-mcmodel=large --with-target-cxxflags=-mcmodel=large \
    >"$work/configure.log" 2>&1
make -j"${JOBS:-8}" all-gcc all-target-libgcc all-target-libstdc++-v3 >"$work/build.log" 2>&1
make -j"${JOBS:-8}" install-gcc install-target-libgcc install-target-libstdc++-v3 >"$work/install.log" 2>&1

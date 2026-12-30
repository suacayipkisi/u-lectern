#!/bin/sh
# U-Lectern as a package of the Linux it runs on: an RPM on Fedora, a .deb on Debian, a pacman package on Arch, in
# build-package/. The release workflow runs this same script in a container of each.
set -eu

cd "$(dirname "$0")/../.."
build=$PWD/build-package
. /etc/os-release

rm -f "$build"/u-lectern*.rpm "$build"/u-lectern*.deb "$build"/u-lectern*.pkg.tar.*
case $ID in
arch) libexec=lib ;; # Arch has no /usr/libexec
*) libexec=libexec ;;
esac
cmake -S . -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_INSTALL_LIBEXECDIR=$libexec
cmake --build "$build"
ctest --test-dir "$build" -j "$(nproc)" --output-on-failure --timeout 120

case $ID in
fedora)
  (cd "$build" && cpack -G RPM)
  ;;
debian)
  (cd "$build" && cpack -G DEB -D CPACK_DEBIAN_PACKAGE_RELEASE="1+deb$VERSION_ID")
  ;;
arch)
  work=$(mktemp -d)
  trap 'rm -rf "$work"' EXIT
  DESTDIR=$work/files cmake --install "$build"
  cp packaging/linux/PKGBUILD "$work"
  version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$build/CMakeCache.txt")
  as=
  if [ "$(id -u)" = 0 ]; then # makepkg refuses root, which a container has
    chown -R nobody: "$work"
    as="setpriv --reuid=nobody --regid=nobody --clear-groups"
  fi
  (cd "$work" && $as env HOME="$work" PKGDEST="$work" ULECTERN_VERSION="$version" ULECTERN_FILES="$work/files" makepkg)
  cp "$work"/*.pkg.tar.* "$build/"
  ;;
*)
  echo "build.sh: no package is made for $ID" >&2
  exit 1
  ;;
esac
ls -l "$build"/u-lectern*.rpm "$build"/u-lectern*.deb "$build"/u-lectern*.pkg.tar.* 2>/dev/null || true

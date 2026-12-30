#!/bin/sh
# U-Lectern for Windows: a folder that runs wherever it is put, its zip and, with Inno Setup 6, the installer, all in
# build-package/. Run it in MSYS2's UCRT64 shell. The release workflow runs this same script.
#
# The folder is laid out as an installed prefix, where GLib and GTK look for their files:
#   bin/       the programs and every DLL they load
#   lib/       gdk-pixbuf's image loaders
#   share/     GTK's settings schemas and icons, GtkSourceView's schemas, U-Lectern's papers
#   licenses/  those of the MSYS2 packages whose files are in the folder, and their versions
set -eu

cd "$(dirname "$0")/../.."
prefix=${MINGW_PREFIX:?run this in the UCRT64 shell of MSYS2}
build=build-package
out=$build/package/u-lectern # not beside u-lectern.exe: MSYS2 takes the one name for the other

cmake -S . -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc
version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' $build/CMakeCache.txt | tr -d '\r')
file=u-lectern-$version-windows-x86_64
cmake --build $build
ctest --test-dir $build -j "$(nproc)" --output-on-failure --timeout 120

rm -rf "$out" "$build/$file.zip" "$build/$file-setup.exe"
cmake --install $build --prefix "$out" --strip

# What is loaded while it runs, so no program names it
loaders=lib/gdk-pixbuf-2.0/2.10.0
mkdir -p "$out/$loaders/loaders" "$out/share/glib-2.0/schemas" "$out/share/icons/hicolor" "$out/licenses"
cp "$prefix/$loaders/loaders/"*.dll "$out/$loaders/loaders/"
cp "$prefix/$loaders/loaders.cache" "$out/$loaders/"
cp "$prefix"/bin/gspawn-win64-helper*.exe "$out/bin/"
cp "$prefix"/share/glib-2.0/schemas/org.gtk.gtk4.*.gschema.xml "$out/share/glib-2.0/schemas/"
glib-compile-schemas "$out/share/glib-2.0/schemas"
cp -r "$prefix/share/icons/Adwaita" "$out/share/icons/"
cp "$prefix/share/icons/hicolor/index.theme" "$out/share/icons/hicolor/"
for dir in language-specs styles; do # without them no language is colored
  mkdir -p "$out/share/gtksourceview-5/$dir"
  cp "$prefix/share/gtksourceview-5/$dir"/*.rng "$out/share/gtksourceview-5/$dir/"
done

# The DLLs of all of them; ldd lists Windows' own too, which stay out
for loaded in "$out"/bin/*.exe "$out/$loaders/loaders/"*.dll; do
  ldd "$loaded" | sed -n "s|.* => \($prefix/bin/[^ ]*\.dll\) .*|\1|p"
done | sort -u >$build/dlls.txt
[ -s $build/dlls.txt ] || { echo "build.sh: ldd found no DLL" >&2; exit 1; }
while read -r dll; do cp "$dll" "$out/bin/"; done <$build/dlls.txt

{
  cat $build/dlls.txt
  ls "$prefix/$loaders/loaders/"*.dll
  echo "$prefix/bin/gspawn-win64-helper.exe"
  echo "$prefix/share/icons/Adwaita/index.theme"
} | xargs pacman -Qqo | sort -u | while read -r package; do
  name=${package#"$MINGW_PACKAGE_PREFIX"-}
  [ ! -d "$prefix/share/licenses/$name" ] || cp -r "$prefix/share/licenses/$name" "$out/licenses/"
  pacman -Q "$package"
done >"$out/licenses/packages.txt"

# It must start with Windows' own folders alone in PATH, as on a machine without MSYS2
shown=$(PATH="$(cygpath -S):$(cygpath -W)" "$out/bin/u-lectern.exe" --version | tr -d '\r')
[ "$shown" = "u-lectern $version" ] || { echo "build.sh: the packaged program said: '$shown'" >&2; exit 1; }

(cd $build/package && cmake -E tar cf "../$file.zip" --format=zip u-lectern)

iscc=$(command -v iscc || true)
for dir in "$(cygpath -F 28)/Programs" "$(cygpath -F 42)" "$(cygpath -F 38)"; do # the user's, then everyone's
  [ -n "$iscc" ] || [ ! -f "$dir/Inno Setup 6/ISCC.exe" ] || iscc="$dir/Inno Setup 6/ISCC.exe"
done
if [ -n "$iscc" ]; then
  "$iscc" -Q "-DAppVersion=$version" packaging/windows/u-lectern.iss
elif [ -n "${CI:-}" ]; then
  echo "build.sh: Inno Setup 6 is not installed" >&2
  exit 1
else
  echo "No installer: Inno Setup 6 is not installed (winget install JRSoftware.InnoSetup)"
fi
du -sh "$out" $build/"$file"*

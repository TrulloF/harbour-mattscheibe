Name:       harbour-mattscheibe
Summary:    Live TV and Mediatheken of the German public broadcasters
Version:    0.2.12
Release:    1
Group:      Qt/Qt
License:    GPLv3
URL:        https://github.com/TrulloF/harbour-mattscheibe

# Private copies of libmpv and FFmpeg (built by Flimmer's 3rdparty/build-deps.sh in the
# build engine) live in the package's lib folder; keep them out of provides/requires.
%global __provides_exclude_from ^%{_datadir}/%{name}/lib/.*$
%global __requires_exclude ^lib(avcodec|avformat|avutil|avfilter|swscale|swresample|mpv|ass|dav1d|uchardet|ssh)\\.so.*$
%define privlib %{_datadir}/%{name}/lib
%define mpvdeps /home/mersdk/flimmer-deps/aarch64/prefix

Requires:   sailfishsilica-qt5 >= 0.10.9
Requires:   libkeepalive
Requires:   nemo-qml-plugin-configuration-qt5
Requires:   nemo-qml-plugin-notifications-qt5

BuildRequires:  pkgconfig(sailfishapp) >= 1.0.2
BuildRequires:  pkgconfig(Qt5Core)
BuildRequires:  pkgconfig(Qt5Qml)
BuildRequires:  pkgconfig(Qt5Quick)
BuildRequires:  pkgconfig(Qt5Network)
BuildRequires:  pkgconfig(libpulse)
BuildRequires:  desktop-file-utils

%description
Mattscheibe shows the live streams of the German public broadcasters with
the current programme, searches their Mediatheken (via MediathekViewWeb),
plays videos with resume support and downloads them for offline viewing.

%define src_root %{_sourcedir}/..

%prep
# Nothing to unpack - we build directly from the source tree

%build
if [ ! -e %{mpvdeps}/lib/libmpv.so ]; then
    echo "libmpv not found in %{mpvdeps}: build harbour-flimmer once first (3rdparty/build-deps.sh)" >&2
    exit 1
fi
%qmake5 %{src_root}/harbour-mattscheibe.pro MPV_DEPS=%{mpvdeps}
%make_build

%install
rm -rf %{buildroot}
mkdir -p %{buildroot}%{_bindir}
install -m 755 harbour-mattscheibe %{buildroot}%{_bindir}/

# private playback libraries (runtime .so files only, symlinks kept)
mkdir -p %{buildroot}%{privlib}
for lib in libavcodec libavformat libavutil libavfilter libswscale libswresample \
           libmpv libass libdav1d libuchardet libssh; do
    cp -a %{mpvdeps}/lib/$lib.so.* %{buildroot}%{privlib}/
done
chmod 755 %{buildroot}%{privlib}/*.so.*

mkdir -p %{buildroot}%{_datadir}/%{name}
cp -r %{src_root}/qml %{buildroot}%{_datadir}/%{name}/


mkdir -p %{buildroot}%{_datadir}/applications
install -m 644 -p %{src_root}/%{name}.desktop %{buildroot}%{_datadir}/applications/
desktop-file-install --delete-original       \
  --dir %{buildroot}%{_datadir}/applications  \
   %{buildroot}%{_datadir}/applications/*.desktop

for size in 86x86 108x108 128x128 172x172; do
    mkdir -p %{buildroot}%{_datadir}/icons/hicolor/${size}/apps
    install -m 644 -p %{src_root}/icons/${size}/%{name}.png \
        %{buildroot}%{_datadir}/icons/hicolor/${size}/apps/
done


%post
# One-time move of the app's data from the old organization folder
# (org.tplabs) to io.github.trullof: the sandbox only shows the app its own
# folders, so the app itself cannot reach the old ones.
for home in /home/*; do
    for base in .local/share .config .cache; do
        old="$home/$base/org.tplabs/harbour-mattscheibe"
        newparent="$home/$base/io.github.trullof"
        if [ -d "$old" ] && [ ! -e "$newparent/harbour-mattscheibe" ]; then
            if [ ! -d "$newparent" ]; then
                mkdir -p "$newparent"
                chown "$(stat -c %u:%g "$home/$base/org.tplabs")" "$newparent" || :
                chmod 700 "$newparent" || :
            fi
            mv "$old" "$newparent/harbour-mattscheibe" || :
            rmdir "$home/$base/org.tplabs" 2>/dev/null || :
        fi
    done
done
exit 0

%files
%defattr(-,root,root,-)
%{_bindir}/%{name}
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png

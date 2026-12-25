Name:       toppler
Summary:    Nebulus / Tower Toppler clone with touch controls
Version:    1.3
Release:    10
License:    GPLv2+
URL:        https://gitlab.com/roever/toppler
BuildRequires:  pkgconfig(sdl2)
BuildRequires:  pkgconfig(zlib)
BuildRequires:  desktop-file-utils

%description
Tower Toppler (Nebulus) by Andreas Rover, ported to Sailfish OS:
fullscreen display, touch controls (directional pad + fire
button), game controller support. Sound effects run through a small
SDL2 audio backend because the Sailfish SDK does not ship SDL2_mixer;
the original soundtrack is included as PCM audio.

%prep
# Built directly from the working directory (sfdk), no tarball needed.

%build
cd toppler
# Literal paths on purpose: inside the SDK build environment the rpm
# macros expand to sysroot paths, which would end up baked into DEFS.
# make clean: the SDK build directory persists between builds, stale
# objects with old DEFS would otherwise be reused.
make clean
make %{?_smp_mflags} toppler \
  CXX=%{__cxx} \
  CXXFLAGS="%{optflags} -std=c++17 -Isrc" \
  PREFIX=/usr \
  DATADIR=/usr/share \
  LOCALEDIR=/usr/share/toppler/locale

%install
install -D -m 755 toppler/toppler %{buildroot}%{_bindir}/toppler
install -D -m 644 toppler/toppler.dat \
  %{buildroot}%{_datadir}/toppler/toppler.dat
install -D -m 644 toppler/toppler.wav %{buildroot}%{_datadir}/toppler/toppler.wav
install -D -m 644 toppler.desktop \
  %{buildroot}%{_datadir}/applications/toppler.desktop
for s in 86 108 128 172; do
  install -D -m 644 icons/${s}x${s}/toppler.png \
    %{buildroot}%{_datadir}/icons/hicolor/${s}x${s}/apps/toppler.png
done
# translations are compiled on the host (msgfmt), arch independent.
# They go into the game's own datadir: the SDK's rpmbuild refuses to
# package /usr/share/locale globs ("installed but unpackaged").
for d in locales/*; do
  lang=$(basename "$d")
  install -D -m 644 "$d/LC_MESSAGES/toppler.mo" \
    %{buildroot}%{_datadir}/toppler/locale/$lang/LC_MESSAGES/toppler.mo
done
desktop-file-install --delete-original \
  --dir %{buildroot}%{_datadir}/applications \
  %{buildroot}%{_datadir}/applications/*.desktop

%files
%defattr(-,root,root,-)
# NOTE: this spec file MUST end with a trailing newline: rpmbuild
# silently drops the last %files entry otherwise ("installed but
# unpackaged file(s) found" errors for the icons).
%{_bindir}/toppler
%{_datadir}/toppler
%{_datadir}/applications/toppler.desktop
%{_datadir}/icons/hicolor/*/apps/toppler.png

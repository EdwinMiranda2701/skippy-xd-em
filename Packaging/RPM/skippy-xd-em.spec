Name:           skippy-xd-em
Version:        VERSION_PLACEHOLDER
Release:        1%{?dist}
Summary:        Full-screen window switcher for X11
License:        GPL-2.0-only
URL:            https://github.com/EdwinMiranda2701/skippy-xd-em
Source0:        %{name}-%{version}.tar.gz
Provides:       skippy-xd = %{version}-%{release}
Obsoletes:      skippy-xd < %{version}-%{release}

BuildRequires:  gcc
BuildRequires:  meson
BuildRequires:  pkgconfig
BuildRequires:  libX11-devel
BuildRequires:  libXft-devel
BuildRequires:  libXrender-devel
BuildRequires:  libXcomposite-devel
BuildRequires:  libXdamage-devel
BuildRequires:  libXfixes-devel
BuildRequires:  libXext-devel
BuildRequires:  libXinerama-devel
BuildRequires:  libjpeg-turbo-devel
BuildRequires:  giflib-devel
BuildRequires:  libpng-devel

%description
Skippy-XD-EM is a full-screen task switcher for X11 with live thumbnails
of all open windows, similar to the Expose feature in macOS.
It is window-manager agnostic and works with any EWMH-compliant WM.

%prep
%autosetup

%build
%meson
%meson_build

%install
%meson_install

%files
%license COPYING
%{_bindir}/skippy-xd-em
%{_mandir}/man1/skippy-xd-em.1*
%config(noreplace) /etc/xdg/skippy-xd-em.rc

%changelog
* $(date '+%a %b %d %Y') Edwin Miranda <EdwinMiranda2701@users.noreply.github.com> - VERSION_PLACEHOLDER-1
- Release VERSION_PLACEHOLDER

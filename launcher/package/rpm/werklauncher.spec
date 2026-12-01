Name:           werklauncher
Version:        1.1.5
Release:        1%{?dist}
Summary:        Fast, modern, and lightweight Minecraft launcher
Summary(uk):    Швидкий, сучасний та оптимізований лаунчер Minecraft

License:        ASL 2.0
URL:            https://werklauncher.com
ExclusiveArch:  x86_64 aarch64

BuildRequires:  cmake >= 3.16
BuildRequires:  ninja-build
BuildRequires:  gcc-c++
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtdeclarative-devel
BuildRequires:  qt6-qtsvg-devel
BuildRequires:  zlib-devel
BuildRequires:  desktop-file-utils
BuildRequires:  libappstream-glib

Requires:       qt6-qtbase
Requires:       qt6-qtdeclarative
Requires:       qt6-qtsvg
Requires:       java-17-openjdk
Requires:       zlib

Provides:       werklauncher = %{version}-%{release}
Provides:       WerkLauncher = %{version}-%{release}

%description
WerkLauncher is a high-performance, modern Minecraft launcher featuring
a sleek QML interface, ultra-low memory footprint, and native modpack support.

%description -l uk
WerkLauncher — швидкий та сучасний лаунчер Minecraft з елегантним QML-інтерфейсом,
наднизьким споживанням оперативної пам'яті та вбудованою підтримкою модпаків.

%prep

%build

%install
mkdir -p %{buildroot}/opt/werklauncher
install -m 0755 out/build/x64-Release/WerkLauncher %{buildroot}/opt/werklauncher/WerkLauncher
cp -r out/build/x64-Release/jars %{buildroot}/opt/werklauncher/ 2>/dev/null || true

mkdir -p %{buildroot}/%{_bindir}
ln -s /opt/werklauncher/WerkLauncher %{buildroot}/%{_bindir}/werklauncher

mkdir -p %{buildroot}/%{_datadir}/applications
desktop-file-install --dir=%{buildroot}%{_datadir}/applications WerkLauncher.desktop

mkdir -p %{buildroot}/%{_datadir}/metainfo
install -m 0644 launcher/package/ubuntu/com.werklauncher.WerkLauncher.metainfo.xml %{buildroot}/%{_datadir}/metainfo/com.werklauncher.WerkLauncher.metainfo.xml

mkdir -p %{buildroot}/%{_datadir}/icons/hicolor/scalable/apps
install -m 0644 branding/logo.svg %{buildroot}/%{_datadir}/icons/hicolor/scalable/apps/werklauncher.svg

%check
appstream-util validate-relax --nonet %{buildroot}%{_datadir}/metainfo/com.werklauncher.WerkLauncher.metainfo.xml

%files
/opt/werklauncher
%{_bindir}/werklauncher
%{_datadir}/applications/WerkLauncher.desktop
%{_datadir}/metainfo/com.werklauncher.WerkLauncher.metainfo.xml
%{_datadir}/icons/hicolor/scalable/apps/werklauncher.svg

%changelog
* Sat Nov 28 2026 Vorwerkua Studio <support@werklauncher.com> - 1.1.5-1
- QML unification, RAM optimization, and multi-OS installer rebranding.

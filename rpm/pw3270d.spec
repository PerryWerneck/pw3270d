#
# spec file for package pw3270d
#
# Copyright (c) <2026> Perry Werneck <perry.werneck@gmail.com>
#
# All modifications and additions to the file contributed by third parties
# remain the property of their copyright owners, unless otherwise agreed
# upon. The license for this file, and modifications and additions to the
# file, is the same license as for the pristine package itself (unless the
# license for the pristine package is not an Open Source License, in which
# case the license is the MIT License). An "Open Source License" is a
# license that conforms to the Open Source Definition (Version 1.9)
# published by the Open Source Initiative.

# Please submit bugfixes or comments via https://github.com/PerryWerneck/pw3270d/issues
#

Name:				pw3270d
Version: 			1.0.0
Release:			0
Summary:			Web gateway for TN3270
License:			LGPL-3.0-only
Group:				Productivity/Networking/Web/Servers
URL:				https://github.com/PerryWerneck/pw3270d

Source:				%{name}-%{version}.tar.xz

Requires:			%{name}-branding = %{version}
%systemd_requires

BuildRequires:		meson
BuildRequires:		gcc-c++ 
BuildRequires:		pkgconfig(libudjat) >= 3.0.0
BuildRequires:		pkgconfig(lib3270) >= 6.0.0
BuildRequires:		pkgconfig(civetweb)
BuildRequires:		pkgconfig(glib-2.0)
BuildRequires:		pkgconfig(json)
BuildRequires:		pkgconfig(uuid)
BuildRequires:		pkgconfig(openssl)
BuildRequires:		pkgconfig(glibmm-2.68)
BuildRequires:		python3dist(css-html-js-minify)
BuildRequires:		fdupes

%description
Web-based TN3270 emulator. `pw3270d` is an HTTP and WebSocket daemon 
that hosts tn3270 sessions and serves a browser terminal

%package branding-upstream
Requires:		%{name}
Supplements:	(%{name} and branding-upstream)
Provides:		%{name}-branding = %{version}
Conflicts:		%{name}-branding = %{version}
Summary:		Upstream branding for %{name}
Group:			Productivity/Networking/Web/Servers
BuildArch:		noarch

%description branding-upstream
Web-based TN3270 emulator. `pw3270d` is an HTTP and WebSocket daemon 
that hosts tn3270 sessions and serves a browser terminal

This package contains the upstream branding for %{name}.

%package apache
Requires:		%{name}
Requires(post):	apache2
Supplements:	(%{name} and apache2)
Summary:		Apache2 configuration files for %{name}
Group:			Productivity/Networking/Web/Servers
BuildArch:		noarch

%description apache
Web-based TN3270 emulator. `pw3270d` is an HTTP and WebSocket daemon 
that hosts tn3270 sessions and serves a browser terminal

This package contains the apache configuration for %{name}.

%prep
%autosetup
%meson

%build
%meson_build

%install
%meson_install

mkdir -p %{buildroot}/srv/www/htdocs/%{name}
install --mode=644 htdocs/* %{buildroot}/srv/www/htdocs/%{name}
css-html-js-minify --overwrite %{buildroot}/srv/www/htdocs/%{name}/

%fdupes %{buildroot}/%{_prefix}

%pre
%service_add_pre %{name}.service

%post
%service_add_post %{name}.service

%preun
%service_del_preun %{name}.service

%postun
%service_del_postun %{name}.service

%post apache
a2enmod proxy
a2enmod proxy_http 
a2enmod proxy_wstunnel
%restart_on_update apache2

%files
%defattr(-,root,root)
%license LICENSE
%doc README.md
%{_bindir}/pw3270d
%dir /srv/www
%dir /srv/www/htdocs
%dir /srv/www/htdocs/%{name}
/srv/www/htdocs/%{name}/*.js

%dir /usr/lib/firewalld
%dir /usr/lib/firewalld/services
%attr(0644,root,root) /usr/lib/firewalld/services/*
%attr(0644,root,root) %{_unitdir}/%{name}.service
%dir %{_sysconfdir}/%{name}.conf.d
%config(noreplace) %{_sysconfdir}/%{name}.conf.d/00-defaults.conf

%files branding-upstream
%defattr(-,root,root)
/srv/www/htdocs/%{name}/*.html
/srv/www/htdocs/%{name}/*.css

%files apache
%defattr(-,root,root)
%dir /etc/apache2
%dir /etc/apache2/conf.d
%config(noreplace) %{_sysconfdir}/apache2/conf.d/%{name}.conf

%changelog

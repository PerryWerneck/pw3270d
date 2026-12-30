# Maintainer: Perry Werneck <perry.werneck@gmail.com>

# SPDX-License-Identifier: LGPL-3.0-or-later 

# Copyright (C) 2024 Perry Werneck <perry.werneck@gmail.com>
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU Lesser General Public License as published
# by the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU Lesser General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

project(
	'pw3270d', 
	['cpp','c'],
	version: '1.0.0',
	default_options : [ 
    'c_std=c11', 
    'cpp_std=c++17', 
    'buildtype=release', 
    'default_library=shared' 
  ],
	license: 'GPL-3.0-or-later',
)

product_name='pw3270'
project_description = 'Web based tn3270 emulator'
project_domain = 'br.app."@0@".web'.format(product_name)

#
# Versioning
#
pkg_version = meson.project_version()
version_array = pkg_version.split('.')
pkg_major_version = version_array[0].to_int()
pkg_minor_version = version_array[1].to_int()
pkg_micro_version = version_array[2].to_int()

#
# Configuration
#
app_conf = configuration_data()
app_conf.set_quoted('PACKAGE_NAME', meson.project_name())
app_conf.set_quoted('PRODUCT_NAME', product_name)
app_conf.set_quoted('PACKAGE_VERSION', meson.project_version())
app_conf.set_quoted('PACKAGE_DESCRIPTION', project_description)
app_conf.set('PACKAGE_VERSION_MAJOR', pkg_major_version)
app_conf.set('PACKAGE_VERSION_MINOR', pkg_minor_version)
app_conf.set('PACKAGE_VERSION_MICRO', pkg_micro_version)

#
# i18n
#
#subdir('po')

lib3270 = dependency(
  'lib3270', 
  fallback: [ 'lib3270' ],
  default_options: [
    'default_library=static', 
    'product_name="@0@"'.format(product_name),
    'product_title="@0@"'.format(project_description),
    'product_domain=@0@'.format(project_domain),
    'gtk_doc=disabled',
    'doxygen=disabled',
    'introspection=disabled'
  ]
)
app_conf.set(
  'LIB3270_REVISION',
  lib3270.get_variable(pkgconfig: 'rpq_revision', internal: 'rpq_revision')
)

libudjat = dependency(
  'libudjat',
  required: true, 
  version: '>=3.0.0',
  fallback: ['libudjat'],
  default_options: [
    'default_library=static', 
    'product_name="@0@"'.format(product_name),
    'product_title="@0@"'.format(project_description),
    'product_domain=@0@'.format(project_domain),
    'enable_pugixml=false',
    'enable_vmdetect=false',
    'enable_dmiget=false',
    'enable_docs=false'
  ],
)

civetweb = dependency(
  'civetweb', 
  fallback: [ 'civetweb', 'civetweb_dep' ]
)
app_conf.set('HAVE_CIVETWEB', 1)

openssl = dependency('openssl')
app_conf.set('HAVE_OPENSSL', 1)

# opentelemetry = dependency(
#   'opentelemetry', 
#   fallback: [ 'opentelemetry', 'opentelemetry' ]
# )
# app_conf.set('HAVE_OPENTELEMETRY', 1)

deps = [
  dependency('json'),
  dependency('glibmm-2.68'),
  civetweb,
  openssl,
  dependency(
    'uuid', 
  ),  
  libudjat,
  lib3270,
#  opentelemetry,opentelemetry = dependency(
#   'opentelemetry', 
#   fallback: [ 'opentelemetry', 'opentelemetry' ]
# )
# app_conf.set('HAVE_OPENTELEMETRY', 1)

]

#
# Compiler flags
#
cxx = meson.get_compiler('cpp')
enable_debug = get_option('debug') or get_option('buildtype').contains('debug')

time_epoch = run_command('sh', '-c', 'echo "$SOURCE_DATE_EPOCH"', check : true).stdout().strip()
if time_epoch == ''
  time_epoch = run_command('date','+%Y%m%d', check: true).stdout().strip()
endif

compiler_flags_common = [
  '-ggdb3',
  '-fvisibility=hidden',
  '-fPIC',
  '-DBUILD_DATE='+time_epoch,
  '-Wno-overloaded-virtual',
]

if enable_debug
  compiler_flags_common += [
	  '-DDEBUG=1'
  ]
else
  compiler_flags_common += [
	  '-DNDEBUG=1'
  ]
endif

compiler_flags_common += [
  '-DHAVE_CONFIG_H=1'
]

global_cxxflags = cxx.get_supported_arguments(compiler_flags_common)

add_project_arguments(global_cxxflags, language: 'cpp')

#
# Linux standards
#
if cxx.compiles('#include <unistd.h>', name : 'unistd.h')
  app_conf.set('HAVE_UNISTD_H', 1)
endif

includes_dir = include_directories('src/include')

#
# Sources
#
sources = [
  'src/main.cpp',
  'src/application/application.cpp',
  'src/application/session.cpp',
  'src/application/session_handler.cpp',
  'src/application/session_process.cpp',
  'src/application/lib3270_glue.cpp',
  'src/application/websocket_handler.cpp',
  'src/application/static_handler.cpp',
  'src/application/keyboard.cpp',
]

#
# OS dependencies
#
if host_machine.system() == 'windows'

  sources += [
    import('windows').compile_resources(
      configure_file(
        input : 'src/os/windows/resources.rc.in',
        output : 'resources.rc',
        configuration : app_conf
      )
    )
  ]

endif

#
# Targets
#
config_src = [
  configure_file(
      output : 'config.h', 
      configuration : app_conf
  )
]

executable(
  meson.project_name(),
  sources,
  install: true,
  dependencies: deps,
  include_directories: includes_dir
)

#
# systemd unit. libudjat reports READY=1 and the watchdog ping.
# firewalld service definition for TCP 8370 (HTTP / WebSocket).
#
if host_machine.system() == 'linux'
  systemd = dependency('systemd', required: false)
  if systemd.found()
    unit_conf = configuration_data()
    unit_conf.set('BINDIR', get_option('prefix') / get_option('bindir'))
    unit_conf.set('DATADIR', get_option('prefix') / get_option('datadir') / meson.project_name())
    unit_conf.set('DESCRIPTION', project_description)

    configure_file(
      input: 'system/pw3270d.service.in',
      output: 'pw3270d.service',
      configuration: unit_conf,
      install: true,
      install_dir: systemd.get_variable(pkgconfig: 'systemdsystemunitdir'),
    )
  endif

  install_data(
    'system/pw3270d.xml',
    install_dir: get_option('prefix') / 'lib' / 'firewalld' / 'services',
  )

  install_data(
    'system/apache.conf',
    rename: 'pw3270d.conf',
    install_dir: get_option('sysconfdir') / 'apache2' / 'conf.d',
  )

  install_data(
    'conf/00-defaults.conf',
    'conf/10-keyboard.conf',
    install_dir: get_option('sysconfdir') / (meson.project_name() + '.conf.d'),
  )

  install_data(
    'htdocs/index.html',
    'htdocs/pw3270.js',
    'htdocs/style.css',
    install_dir: '/srv/www/htdocs' / (meson.project_name()),
  )

  scour = find_program('scour', required: false)
	if scour.found()

		custom_target(
			'icon',
			command: [ 
				scour,
				meson.project_source_root() + '/htdocs/icon.svg',
				'icon.svg',
			],
			output: 'icon.svg',
			install: true,
			install_dir: '/srv/www/htdocs' / (meson.project_name()),
		)

  else

    install_data(
      'htdocs/icon.svg',
			install_dir: '/srv/www/htdocs' / (meson.project_name()),
    )

  endif

endif




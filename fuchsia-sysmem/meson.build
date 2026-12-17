# Copyright 2026 The Magma GPU Project
# SPDX-License-Identifier: MIT

project(
  'fuchsia-sysmem',
  ['c', 'cpp'],
  version : '0.1.0',
  license : 'MIT',
  meson_version : '>= 1.3.0',
  default_options : [
    'cpp_std=c++20',
  ],
)

if host_machine.system() != 'fuchsia'
  error('fuchsia-sysmem is only supported on Fuchsia')
endif

subdir('src')

meson.override_dependency('fuchsia-sysmem', dep_fuchsia_sysmem)

# Copyright 2026 The Magma GPU Project
# SPDX-License-Identifier: MIT

dep_fuchsia_sysmem2_fidl = [
  dependency('fuchsia.sysmem2', fallback : ['fuchsia-sdk', 'fuchsia_sysmem2_dep']),
  dependency('fuchsia.images2', fallback : ['fuchsia-sdk', 'fuchsia_images2_dep']),
  dependency('fuchsia.math', fallback : ['fuchsia-sdk', 'fuchsia_math_dep']),
  dependency('zircon', fallback : ['fuchsia-sdk', 'zircon_dep']),
]

inc_fuchsia_sysmem = include_directories('../include')

libfuchsia_sysmem = static_library(
  'fuchsia_sysmem',
  'fuchsia_sysmem.cc',
  pic : true,
  gnu_symbol_visibility : 'hidden',
  override_options : ['cpp_std=c++20'],
  include_directories : inc_fuchsia_sysmem,
  dependencies : dep_fuchsia_sysmem2_fidl,
)

dep_fuchsia_sysmem = declare_dependency(
  link_with : libfuchsia_sysmem,
  dependencies : dep_fuchsia_sysmem2_fidl,
  include_directories : inc_fuchsia_sysmem,
)

util_src = files([
  'util_env.cpp',
  'util_string.cpp',
  # 'util_fps_limiter.cpp',
  # 'util_flush.cpp',
  # 'util_gdi.cpp',
  # 'util_luid.cpp',
  # 'util_matrix.cpp',
  # 'util_shared_res.cpp',
  # 'util_sleep.cpp',
  'util_bloom.cpp',
  'util_md5.cpp',

  'thread.cpp',

  'com/com_guid.cpp',
  'com/com_private_data.cpp',

  'config/config.cpp',

  'log/log.cpp',
  'log/trace.cpp',

  'sha1/sha1.c',
  'sha1/sha1_util.cpp',
])

util_deps = [ win32_dep ]
if not mullion_crossbuild
  util_deps += dependency('appleframeworks', modules : ['CoreGraphics'])
  util_src += files([
    'wsi_monitor_headless.cpp',
    'wsi_window_headless.cpp',
    'wsi_platform_darwin.cpp',
  ])
else
  util_src += files([
    'wsi_monitor_win32.cpp',
    'wsi_window_win32.cpp',
    'wsi_platform_win32.cpp',
  ])
endif

util_lib = static_library('util', util_src,
  dependencies        : [ util_deps ],
  include_directories : [ mullion_include_path ],
)

util_dep = declare_dependency(
  link_with           : [ util_lib ],
  dependencies        : [ util_deps ],
  include_directories : [ include_directories('.') ],
)

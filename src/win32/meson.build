win32_dll = shared_library('w3win32', ['win32.cpp', 'cocoa.mm'],
  name_prefix         : '',
  include_directories : [ mullion_include_path ],
  link_args           : ['-framework', 'AppKit', '-framework', 'CoreGraphics'],
  install             : false,
)
win32_dep = declare_dependency(link_with : [ win32_dll ])

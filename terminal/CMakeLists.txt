# The terminal: the window a person works at (docs/terminal.md).

# What a line means, with no window and no session in it, so that a test reaches all of it.
add_library(terminal-line STATIC aliases.cpp commands.cpp line.cpp link.cpp)
target_link_libraries(terminal-line PUBLIC zengine loom::terminal loom::bridge PRIVATE zengine-warnings)
zen_detail_same_runtime(terminal-line)

zen_add_test(test-line test_line.cpp)
target_link_libraries(test-line PRIVATE terminal-line living-mail living-store)

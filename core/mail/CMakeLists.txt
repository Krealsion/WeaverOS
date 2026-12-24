# living-mail: the session's letters on disk (post_office.cpp) and their shapes (mail.hpp). The
# mail weave itself is the session's (session/mail.cpp). On Zengine, for the shapes.
add_library(living-mail STATIC post_office.cpp mail.hpp)
target_include_directories(living-mail PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" PRIVATE "${PROJECT_SOURCE_DIR}/session")
target_link_libraries(living-mail PUBLIC zengine PRIVATE living-home)
if(COMMAND zen_detail_same_runtime)
  zen_detail_same_runtime(living-mail)
endif()

if(PROJECT_IS_TOP_LEVEL AND COMMAND zen_add_test) # a piece's ctest has the piece's own
  zen_add_test(test-living-mail test_mail.cpp)
  target_link_libraries(test-living-mail PRIVATE living-mail)
endif()

# A weave that hears of letters and asks for one when told to, for kit/checks/letters.py.
add_library(mail-listener SHARED mail_listener.cpp)
set_target_properties(mail-listener PROPERTIES PREFIX "")
target_link_libraries(mail-listener PRIVATE loom::core loom::switchboard zengine-warnings)
target_include_directories(mail-listener PRIVATE "${ZENGINE_DIR}/include")
loom_weave_build_contract(mail-listener)
if(COMMAND zen_detail_same_runtime)
  zen_detail_same_runtime(mail-listener)
endif()

# CMake generated Testfile for 
# Source directory: /home/kaczynski/Downloads/AeroBubbles
# Build directory: /home/kaczynski/Downloads/AeroBubbles/build
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test("appstreamtest" "/usr/bin/cmake" "-DAPPSTREAMCLI=/usr/bin/appstreamcli" "-DINSTALL_FILES=/home/kaczynski/Downloads/AeroBubbles/build/install_manifest.txt" "-P" "/usr/share/ECM/kde-modules/appstreamtest.cmake")
set_tests_properties("appstreamtest" PROPERTIES  _CMAKE_TEST_BUILD_DEPENDS "" _BACKTRACE_TRIPLES "/usr/share/ECM/kde-modules/KDECMakeSettings.cmake;177;add_test;/usr/share/ECM/kde-modules/KDECMakeSettings.cmake;195;appstreamtest;/usr/share/ECM/kde-modules/KDECMakeSettings.cmake;0;;/home/kaczynski/Downloads/AeroBubbles/CMakeLists.txt;15;include;/home/kaczynski/Downloads/AeroBubbles/CMakeLists.txt;0;")

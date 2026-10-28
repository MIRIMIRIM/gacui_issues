cmake_minimum_required(VERSION 3.25)
project(GacuiIssueRepro LANGUAGES CXX)
if(NOT WIN32 OR NOT MSVC)
    message(FATAL_ERROR "These reproductions target the Windows native GacUI SDK")
endif()

# Point this at the Import directory of a GacUI Release checkout, for example:
#   cmake -S . -B build -DGACUI_IMPORT_DIR=/path/to/Release/Import
set(GACUI_IMPORT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/gacui/Import" CACHE PATH
    "Directory containing GacUI.cpp, GacUI.Windows.cpp and the Vlpp sources")
if(NOT EXISTS "${GACUI_IMPORT_DIR}/GacUI.cpp")
    message(FATAL_ERROR "GACUI_IMPORT_DIR does not contain GacUI.cpp: ${GACUI_IMPORT_DIR}")
endif()

add_executable(gacui-repro main.cpp extra_repros.cpp
    "${GACUI_IMPORT_DIR}/Vlpp.cpp" "${GACUI_IMPORT_DIR}/Vlpp.Windows.cpp"
    "${GACUI_IMPORT_DIR}/VlppOS.cpp" "${GACUI_IMPORT_DIR}/VlppOS.Windows.cpp"
    "${GACUI_IMPORT_DIR}/VlppRegex.cpp" "${GACUI_IMPORT_DIR}/VlppReflection.cpp"
    "${GACUI_IMPORT_DIR}/VlppGlrParser.cpp" "${GACUI_IMPORT_DIR}/VlppWorkflowLibrary.cpp"
    "${GACUI_IMPORT_DIR}/GacUI.cpp" "${GACUI_IMPORT_DIR}/GacUI.Windows.cpp"
    "${GACUI_IMPORT_DIR}/Skins/DarkSkin/DarkSkin.cpp")
target_include_directories(gacui-repro SYSTEM PRIVATE "${GACUI_IMPORT_DIR}")
target_compile_features(gacui-repro PRIVATE cxx_std_20)
target_compile_definitions(gacui-repro PRIVATE VCZH_DEBUG_NO_REFLECTION UNICODE _UNICODE _WIN32_WINNT=0x0A00)
target_compile_options(gacui-repro PRIVATE /W3 /bigobj /utf-8 /MP)
set_target_properties(gacui-repro PROPERTIES CXX_CLANG_TIDY "")
target_link_options(gacui-repro PRIVATE /INCREMENTAL:NO)

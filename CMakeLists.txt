# CMakeList.txt: проект CMake для generator_add_graphs; включите исходный код и определения,
# укажите здесь логику для конкретного проекта.
#
cmake_minimum_required (VERSION 3.10)

# Включение горячей перезагрузки для компиляторов MSVC, если поддерживается.
if (POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

project ("generator_add_graphs")

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Charts)
find_package(rapidcsv REQUIRED)

# Добавьте источник в исполняемый файл этого проекта.
add_executable (generator_add_graphs "generator_add_graphs.cpp" "generator_add_graphs.h")

if (CMAKE_VERSION VERSION_GREATER 3.12)
  set_property(TARGET generator_add_graphs PROPERTY CXX_STANDARD 20)
endif()



# TODO: Добавьте тесты и целевые объекты, если это необходимо.
target_link_libraries(generator_add_graphs PRIVATE Qt6::Widgets Qt6::Charts rapidcsv::rapidcsv)
set_target_properties(generator_add_graphs PROPERTIES VS_DEBUGGER_ENVIRONMENT "PATH=${Qt6_DIR}/../../../bin\;%PATH%\nQT_QPA_PLATFORM_PLUGIN_PATH=${Qt6_DIR}/../../../plugins")
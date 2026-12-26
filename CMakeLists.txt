cmake_minimum_required(VERSION 3.16)
project(far2l_lng_editor VERSION 1.0.0 LANGUAGES CXX)

# Require C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Enable compiler warnings
if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Find wxWidgets (minimum 3.0, recommended 3.2+)
find_package(wxWidgets REQUIRED COMPONENTS core base adv net)
include(${wxWidgets_USE_FILE})

# Threading support for background HTTP/AI requests (std::thread)
find_package(Threads REQUIRED)

# Optional local spell checking via Enchant (supports Hunspell, Aspell, Nuspell, etc.)
find_package(PkgConfig QUIET)
set(HAVE_ENCHANT FALSE)
if(PkgConfig_FOUND)
    pkg_check_modules(ENCHANT enchant-2)
    if(NOT ENCHANT_FOUND)
        pkg_check_modules(ENCHANT enchant)
    endif()
    if(ENCHANT_FOUND)
        set(HAVE_ENCHANT TRUE)
        message(STATUS "Enchant spell checker found: ${ENCHANT_VERSION}")
    else()
        message(STATUS "Enchant not found; building without local spell checking. Install libenchant-2-dev to enable.")
    endif()
endif()

# Optional HTTPS AI translation client via libcurl (OpenAI-compatible / Gemini REST APIs)
find_package(CURL QUIET)
if(CURL_FOUND)
    message(STATUS "libcurl found: ${CURL_VERSION_STRING} (AI API translation enabled)")
else()
    message(STATUS "libcurl not found; building without AI API translation. Install libcurl4-openssl-dev to enable.")
endif()

# Source files
set(SOURCES
    src/TranslationEditorApp.cpp
    src/MainFrame.cpp
    src/FarLngParser.cpp
    src/SpellChecker.cpp
    src/AiTranslator.cpp
)

set(HEADERS
    src/TranslationEditorApp.h
    src/MainFrame.h
    src/FarLngParser.h
    src/FarLngData.h
    src/SpellChecker.h
    src/AiTranslator.h
)

# Executable
add_executable(far2l_lng_editor ${SOURCES} ${HEADERS})

target_include_directories(far2l_lng_editor PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(far2l_lng_editor PRIVATE ${wxWidgets_LIBRARIES} Threads::Threads)

if(HAVE_ENCHANT)
    target_compile_definitions(far2l_lng_editor PRIVATE HAVE_ENCHANT=1)
    target_include_directories(far2l_lng_editor PRIVATE ${ENCHANT_INCLUDE_DIRS})
    target_link_directories(far2l_lng_editor PRIVATE ${ENCHANT_LIBRARY_DIRS})
    target_link_libraries(far2l_lng_editor PRIVATE ${ENCHANT_LIBRARIES})
endif()

if(CURL_FOUND)
    target_compile_definitions(far2l_lng_editor PRIVATE HAVE_CURL=1)
    target_include_directories(far2l_lng_editor PRIVATE ${CURL_INCLUDE_DIRS})
    target_link_libraries(far2l_lng_editor PRIVATE ${CURL_LIBRARIES})
endif()

# Installation target
install(TARGETS far2l_lng_editor DESTINATION bin)

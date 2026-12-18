cmake_minimum_required(VERSION 3.22)
project(QuestArtwork LANGUAGES C CXX)
find_package(OpenXR REQUIRED CONFIG)
set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(GLUE "${ANDROID_NDK}/sources/android/native_app_glue")
add_library(artwork SHARED
    "${GLUE}/android_native_app_glue.c"
    "${ROOT}/core/artist.c"
    src/main/cpp/artwork_host.cpp
    src/main/cpp/main.cpp
    src/main/cpp/modal.cpp)
target_compile_features(artwork PRIVATE c_std_11 cxx_std_17)
target_compile_definitions(artwork PRIVATE
    XR_USE_PLATFORM_ANDROID XR_USE_GRAPHICS_API_OPENGL_ES
    ART_MODEL="${PIECE}.h" ART_STYLE=${FORM} ART_MIC=${MIC} ART_CAMERA=${CAMERA})
target_include_directories(artwork PRIVATE "${GLUE}" "${ROOT}/core" "${ROOT}/models")
target_link_libraries(artwork PRIVATE OpenXR::openxr_loader android log EGL GLESv3 aaudio m)
if(CAMERA)
    target_link_libraries(artwork PRIVATE camera2ndk mediandk)
endif()

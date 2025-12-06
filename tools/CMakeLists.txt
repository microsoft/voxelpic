
FetchContent_Declare(
  cargs
  GIT_REPOSITORY https://github.com/likle/cargs
  GIT_TAG        v1.2.0
)

FetchContent_MakeAvailable(cargs)

find_package(PNG)
find_package(JPEG)

add_executable(vpic main.c)

target_link_libraries(vpic
  PRIVATE
    voxelpic::voxelpic
    cargs
)

if( PNG_Found )
    target_link_libraries(vpic PRIVATE png)
    target_compile_definitions(vpic PRIVATE "VOXELPIC_PNG")
else()
    message("libpng not found: vpic PNG I/O disabled")
endif()

if( JPEG_Found )
    target_link_libraries(vpic PRIVATE jpeg)
    target_compile_definitions(vpic PRIVATE "VOXELPIC_JPEG")
else()
    message("libjpeg not found: vpic JPEG I/O disabled")
endif()

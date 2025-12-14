
FetchContent_Declare(
  cargs
  GIT_REPOSITORY https://github.com/likle/cargs
  GIT_TAG        v1.2.0
)

FetchContent_MakeAvailable(cargs)

find_package(PNG)

add_executable(vpic vpic.c)

target_link_libraries(vpic
  PRIVATE
    voxelpic::voxelpic
    cargs
)

if( PNG_FOUND )
    target_link_libraries(vpic PRIVATE png)
    target_compile_definitions(vpic PRIVATE VOXELPIC_PNG)
else()
    message("libpng not found: vpic PNG I/O disabled")
endif()

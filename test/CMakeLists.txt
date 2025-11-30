add_executable(voxel_test voxel_test.c)
target_link_libraries(voxel_test
  PRIVATE 
  voxelpic::voxelpic)

add_executable(color_test color_test.c)
target_link_libraries(color_test
  PRIVATE
  voxelpic::voxelpic)


add_test(NAME voxel_test_1 COMMAND voxel_test voxels_1.txt WORKING_DIRECTORY $<TARGET_FILE_DIR:voxel_test>)
add_test(NAME voxel_test_2 COMMAND voxel_test voxels_2.txt WORKING_DIRECTORY $<TARGET_FILE_DIR:voxel_test>)
add_test(NAME voxel_test_3 COMMAND voxel_test voxels_3.txt WORKING_DIRECTORY $<TARGET_FILE_DIR:voxel_test>)
add_test(NAME voxel_test_4 COMMAND voxel_test voxels_4.txt WORKING_DIRECTORY $<TARGET_FILE_DIR:voxel_test>)
add_test(NAME voxel_test_5 COMMAND voxel_test voxels_5.txt WORKING_DIRECTORY $<TARGET_FILE_DIR:voxel_test>)
add_test(NAME color_test   COMMAND color_test              WORKING_DIRECTORY $<TARGET_FILE_DIR:color_test>)

find_package(Python REQUIRED)

add_custom_command(TARGET voxel_test POST_BUILD
                  COMMAND echo Generating test files
                  COMMAND ${Python_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_generator.py $<TARGET_FILE_DIR:voxel_test>)

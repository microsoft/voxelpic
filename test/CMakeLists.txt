add_executable(voxel_test voxel_test.c)
target_link_libraries(voxel_test
  PRIVATE 
  voxelpic::voxelpic)


add_test(NAME voxel_test_1 COMMAND voxel_test files/voxels_1.txt WORKING_DIRECTORY $<TARGET_FILE_DIR:voxel_test>)


add_custom_command(TARGET voxel_test POST_BUILD
                  COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/../test/files $<TARGET_FILE_DIR:voxel_test>/files)

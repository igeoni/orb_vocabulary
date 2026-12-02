cmake_minimum_required(VERSION 3.16)
project(orb_vocabulary CXX)

set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs features2d)

set(DBOW2_SOURCES
  third_party/DBoW2/DBoW2/BowVector.cpp
  third_party/DBoW2/DBoW2/FeatureVector.cpp
  third_party/DBoW2/DBoW2/FORB.cpp
  third_party/DBoW2/DBoW2/ScoringObject.cpp
  third_party/DBoW2/DUtils/Random.cpp
  third_party/DBoW2/DUtils/Timestamp.cpp)
set_source_files_properties(${DBOW2_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")

add_executable(vocab_train src/vocab_train.cpp ${DBOW2_SOURCES})
target_include_directories(vocab_train SYSTEM PRIVATE third_party/DBoW2)
target_link_libraries(vocab_train PRIVATE ${OpenCV_LIBS})
target_compile_options(vocab_train PRIVATE -Wall -Wextra)

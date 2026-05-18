cmake_minimum_required(VERSION 3.16)
project(WorldModelInterface)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 0.9.9.8
)
FetchContent_MakeAvailable(glm)

add_library(WorldModelInterface
    WorldModelInterface.cpp
    ZeroCopy.cpp
    EndToEndInference.cpp
)

target_include_directories(WorldModelInterface
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(WorldModelInterface
    PUBLIC glm::glm
    PUBLIC pthread
)

add_executable(WorldModelTest
    test.cpp
)

target_link_libraries(WorldModelTest
    PRIVATE WorldModelInterface
)

add_executable(ZeroCopyTest
    zero_copy_test.cpp
)

target_link_libraries(ZeroCopyTest
    PRIVATE WorldModelInterface
)

add_executable(EndToEndInferenceTest
    end_to_end_inference_test.cpp
)

target_link_libraries(EndToEndInferenceTest
    PRIVATE WorldModelInterface
)

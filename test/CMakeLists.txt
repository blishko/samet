add_executable(test_runner main.cpp
        TestCDCL.cpp
        TestIntegers.cpp
        TestRationals.cpp
        TestSATSolver.cpp
        TestSimplex.cpp
        TestTerms.cpp
)
target_include_directories(test_runner PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(test_runner libsamet)
add_test(NAME Tests COMMAND test_runner)
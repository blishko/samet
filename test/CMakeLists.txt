add_executable(test_runner main.cpp
        TestArithmeticSolver.cpp
        TestCDCL.cpp
        TestCommandLine.cpp
        TestDecisionHeuristic.cpp
        TestIntegers.cpp
        TestModel.cpp
        TestProof.cpp
        TestRationals.cpp
        TestSATSolver.cpp
        TestSimplex.cpp
        TestTerms.cpp
        frontend/TestDIMACS.cpp
        frontend/TestSMTLIBLexer.cpp
        frontend/TestSMTLIBParser.cpp
        frontend/TestSMTTermParser.cpp
        regression/TestFullSMTPipeline.cpp

)
target_include_directories(test_runner PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_include_directories(test_runner PUBLIC "${CMAKE_SOURCE_DIR}/test")
target_link_libraries(test_runner libsamet)
add_test(NAME Tests COMMAND test_runner)
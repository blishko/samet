add_library(libsamet)
target_sources(libsamet
    PRIVATE
        cli/CommandLine.cpp
        frontend/dimacs/Driver.cpp
        frontend/dimacs/LratWriter.cpp
        frontend/dimacs/Parser.cpp
        frontend/smt/Interpreter.cpp
        frontend/smt/Lexer.cpp
        frontend/smt/OriginalTerms.cpp
        frontend/smt/Printing.cpp
        frontend/smt/SemanticContext.cpp
        frontend/smt/TermParser.cpp
        frontend/smt/proof/alethe/Arithmetic.cpp
        frontend/smt/proof/alethe/NormalForms.cpp
        frontend/smt/proof/alethe/Printing.cpp
        frontend/smt/proof/alethe/ProofWriter.cpp
        numbers/Integers.cpp
        numbers/LargeIntegerRef.cpp
        numbers/LargeIntegers.cpp
        numbers/Rationals.cpp
        sat/Solver.cpp
        sat/internal/Assignment.cpp
        sat/internal/ClauseMinimizer.cpp
        sat/internal/ConflictAnalysis.cpp
        sat/internal/Context.cpp
        sat/internal/ExternalPropagatorProxy.cpp
        sat/internal/ProofStream.cpp
        smt/Model.cpp
        smt/Statistics.cpp
        smt/arithmetic/Delta.cpp
        smt/arithmetic/Facade.cpp
        smt/arithmetic/Simplex.cpp
        smt/arithmetic/Tableau.cpp
        smt/cdcl/CDCL.cpp
        smt/cdcl/internal/BooleanModule.cpp
        smt/cdcl/internal/Bridge.cpp
        smt/cdcl/internal/Core.cpp
        smt/cdcl/internal/Internalizer.cpp
        smt/cdcl/internal/Preprocessor.cpp
        smt/cdcl/internal/ProofStore.cpp
        smt/cdcl/internal/TheoryModule.cpp
        terms/TermHashTable.cpp
        terms/TermManager.cpp
        terms/TermRef.cpp
        terms/TermTable.cpp
        terms/TypeTable.cpp
        utils/Tracing.cpp
    )
target_include_directories(libsamet PUBLIC "${PROJECT_SOURCE_DIR}/src")

add_executable(samet cli/SMTSolver.cpp)
target_link_libraries(samet libsamet)

add_executable(samet-sat cli/SATSolver.cpp)
target_link_libraries(samet-sat libsamet)

add_library(libsamet)
target_sources(libsamet
    PRIVATE
        numbers/Integers.cpp
        numbers/LargeIntegerRef.cpp
        numbers/LargeIntegers.cpp
        numbers/Rationals.cpp
        terms/TermHashTable.cpp
        terms/TermManager.cpp
        terms/TermTable.cpp
    )
target_include_directories(libsamet PUBLIC "${PROJECT_SOURCE_DIR}/src")

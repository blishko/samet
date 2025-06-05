add_library(libsamet)
target_sources(libsamet
    PRIVATE
        numbers/Integers.cpp
        numbers/LargeIntegerRef.cpp
        numbers/LargeIntegers.cpp
        numbers/Rationals.cpp
    )

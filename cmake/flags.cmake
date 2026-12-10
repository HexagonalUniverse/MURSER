#   <cmake/flags.cmake>
#   -------------------
#
#   Compiler flags.
#       inherited from htpd project...


include_guard(GLOBAL)


#
#
#   C/C++ standard
#
#

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)





#
#
#   Warnings
#
#

set(CC_WARNINGS
        #
        #   General
        #

        -Wall
        -Werror
        -Wextra
        -pedantic


        #
        #   Safety
        #

        -Warray-bounds=2
        -Wcast-align
        -Wconversion
        -Wnull-dereference
        -Wsign-conversion
        -Wsizeof-array-argument
        -Wstrict-prototypes
        -Wtype-limits


        #
        #   Declaration
        #

        -Wbad-function-cast
        -Wcast-qual
        -Wmissing-noreturn


        #
        #   Style
        #

        -Wduplicated-branches
        -Wredundant-decls
        -Wshadow


        #
        #   Control flow
        #

        -Wlogical-op
        -Wswitch


        #
        #   Performance
        #

        -Winline
)


set(CXX_WARNINGS
        #
        #   General
        #

        -Wall
        -Werror
        -Wextra
        -pedantic


        #
        #   Safety
        #

        -Warray-bounds=2
        -Wcast-align
        -Wconversion
        -Wnull-dereference
        -Wsign-conversion
        -Wsizeof-array-argument
        -Wtype-limits


        #
        #   Declaration
        #

        -Wcast-qual
        -Wmissing-noreturn
        -Wnon-virtual-dtor
        -Woverloaded-virtual


        #
        #   Style
        #

        -Wduplicated-branches
        -Wredundant-decls
        -Wshadow
        -Wctor-dtor-privacy
        -Wmissing-declarations
        # -Wold-style-cast # can't live w/o out style casts...


        #
        #   Control flow
        #

        -Wlogical-op
        -Wswitch
        -Wswitch-enum
        -Wsign-compare
        -Wnull-dereference


        #
        #   Performance
        #

        -Winline
        -Wstrict-overflow=5
        -Wpessimizing-move


        #
        #   Others
        #

        #-Wpadded
        -Wundef
        -Wdeprecated
        -Wuninitialized
        -Wmaybe-uninitialized
        -Wfloat-equal


        # o bagulho é doido e o processo é lento
        -Wno-error=inline
        -Wno-error=maybe-uninitialized
        -Wno-error=strict-overflow
)





#
#
#   Diagnostics
#
#

set(CC_DIAGNOSTICS
        -fdiagnostics-show-option
        -fanalyzer
)





#
#
#   Optimization
#
#

set(CC_OPTIMIZATION -O3 -fno-semantic-interposition)

# link-time optimization.
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)




#
#
#   Code organization & rpath
#
#

set(CC_PIC -fPIC)
set(CC_RPATH "-Wl,-rpath,'$$ORIGIN'")


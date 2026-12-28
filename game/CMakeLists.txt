# The game as a simulation: no window, no GPU (GDD INV-1).
add_library(rats_sim STATIC
        sim/rules.cpp
        sim/sim.cpp
)
target_include_directories(rats_sim PUBLIC sim)
target_link_libraries(rats_sim PUBLIC Spaghetti::Engine)
if (NOT MSVC)
    target_compile_options(rats_sim PRIVATE -Wall -Wextra)
endif ()

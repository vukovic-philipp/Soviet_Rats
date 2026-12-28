# The game as a simulation: no window, no GPU (GDD INV-1).
add_library(rats_sim STATIC
        sim/rules.cpp
        sim/sim.cpp
)
target_include_directories(rats_sim PUBLIC sim)
target_link_libraries(rats_sim PUBLIC Spaghetti::Engine)
add_library(rats_net STATIC net/session.cpp)
target_include_directories(rats_net PUBLIC net)
target_link_libraries(rats_net PUBLIC rats_sim)

if (NOT MSVC)
    target_compile_options(rats_sim PRIVATE -Wall -Wextra)
    target_compile_options(rats_net PRIVATE -Wall -Wextra)
endif ()

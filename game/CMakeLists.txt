# The game as a simulation: no window, no GPU (GDD INV-1).
add_library(rats_sim STATIC
        sim/lands.cpp
        sim/terrain.cpp
        sim/contracts.cpp
        sim/rules.cpp
        sim/vehicles.cpp
        sim/bureau.cpp
        sim/damage.cpp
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

add_library(rats_text STATIC client/lang.cpp)       # translations: no dependencies, so tests can check them
target_include_directories(rats_text PUBLIC client)

add_executable(SovietRats
        client/main.cpp
        client/app.cpp
        client/scene.cpp
        client/hud.cpp
        client/ui.cpp
)
target_link_libraries(SovietRats PRIVATE rats_net rats_text)
if (NOT MSVC)
    target_compile_options(SovietRats PRIVATE -Wall -Wextra)
endif ()

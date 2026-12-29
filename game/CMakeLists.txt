# The game as a simulation: no window, no GPU (GDD INV-1).
add_library(rats_sim STATIC
        sim/lands.cpp
        sim/terrain.cpp
        sim/worldgen.cpp
        sim/contracts.cpp
        sim/orders.cpp
        sim/rules.cpp
        sim/vehicles.cpp
        sim/bureau.cpp
        sim/damage.cpp
        sim/mortar.cpp sim/power.cpp
        sim/sim.cpp
        sim/save.cpp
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

add_library(rats_text STATIC client/lang.cpp client/settings.cpp)       # translations and settings: no window, so tests can check them
target_include_directories(rats_text PUBLIC client sim)
target_link_libraries(rats_text PUBLIC Spaghetti::Engine)

add_executable(SovietRats
        client/main.cpp
        client/app.cpp
        client/scene.cpp
        client/hud.cpp
        client/ui.cpp
        client/userdata.cpp
)
target_link_libraries(SovietRats PRIVATE rats_net rats_text)
if (NOT MSVC)
    target_compile_options(SovietRats PRIVATE -Wall -Wextra)
endif ()

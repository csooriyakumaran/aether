add_executable(aether-example
    example.c
)

target_link_libraries(aether-example
    PRIVATE
        aether::aether
)

add_executable(aether-example-timer
    timer.c
)

target_link_libraries(aether-example-timer
    PRIVATE
        aether::aether
)

add_executable(aether-example-hello-cube
    hello_cube.c
)

target_link_libraries(aether-example-hello-cube
    PRIVATE
        aether::aether
        opengl32
)


idf_component_register(
    SRCS "orbit/device.c" "orbit/game.c" "orbit/boards.c"
         "orbit/render.c" "orbit/music.c"
    INCLUDE_DIRS "orbit"
    EMBED_FILES "orbit/art.bin"
    REQUIRES bsp esp_timer esp_lcd nvs_flash
)

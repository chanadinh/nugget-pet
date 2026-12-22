# The skeleton `fw new-app` copies. A display app and its main companion are
# ONE deliverable -- the main UF2 carries the display image inside it -- so
# they live in one folder and are declared by one file, display first.
add_executable(nuggetpet_display display/main.c display/pet.c display/save.c display/battery.c display/rec.c display/voice.c display/nugget.c display/motion.c display/game.c display/alarm.c display/clip.c display/music.c display/minigb_apu.c display/art.c display/font.c)
target_include_directories(nuggetpet_display PRIVATE ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(nuggetpet_display fwog_display_bsp hardware_flash hardware_sync hardware_dma hardware_spi)
# The emulator is not our code and has to be fast.
set_source_files_properties(display/game.c display/minigb_apu.c PROPERTIES COMPILE_OPTIONS "-O2;-w")
# stdio off UART0, linked at the bootloader's 0x10021000 app offset, and
# UF2/bin/map outputs. Every display app must call this.
fwog_display_app(nuggetpet_display
    VERSION 001
    DESCRIPTION "Nugget pet: a little pet with moods, a heart meter, notes sent from a phone, a voice recorder and settings")

# The MP3 decoder is not our code and has to be fast.
file(GLOB HELIX ${CMAKE_CURRENT_LIST_DIR}/main/helix/*.c)
set_source_files_properties(${HELIX} PROPERTIES COMPILE_OPTIONS "-O2;-w;-fwrapv;-DHELIX_M0")
add_executable(nuggetpet_main main/main.c main/bottlenose.c main/notes.c main/starter.c main/starter_image.c main/radio.c main/acurite.c main/weather.c main/tuner.c ${HELIX})
target_include_directories(nuggetpet_main PRIVATE ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(nuggetpet_main fwog_main_bsp hardware_flash hardware_sync)
# The MP3 decoder needs 1.4 KB of stack in one function; the default is 2 KB in all.
target_compile_definitions(nuggetpet_main PRIVATE PICO_STACK_SIZE=0x1000)
# Carries the display firmware inside this UF2. With no argument it embeds
# this folder's own display app. Must come after target_link_libraries: the
# generated source needs fwog_main_bsp's include path.
fwog_embed_display_image(nuggetpet_main)
fwog_main_app(nuggetpet_main
    VERSION 001
    DESCRIPTION "Nugget pet main app carrying the matching display firmware")

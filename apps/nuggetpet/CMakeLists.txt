# Voices you make yourself are never committed (see .gitignore); without them the pets chirp.
set(VOICES)
foreach(who voice princess)
    if(EXISTS ${CMAKE_CURRENT_LIST_DIR}/display/${who}.c)
        list(APPEND VOICES display/${who}.c)
    else()
        list(APPEND VOICES display/${who}_none.c)
    endif()
endforeach()

# The skeleton `fw new-app` copies. A display app and its main companion are
# ONE deliverable -- the main UF2 carries the display image inside it -- so
# they live in one folder and are declared by one file, display first.
# Your own photos, made by gen_photos.py; without them there is no album.
if(EXISTS ${CMAKE_CURRENT_LIST_DIR}/display/photos.c)
    list(APPEND VOICES display/photos.c display/jpeg.c)
endif()

add_executable(nuggetpet_display display/main.c display/pet.c display/save.c display/battery.c display/learn.c display/rec.c ${VOICES} display/nugget.c display/motion.c display/steps.c display/game.c display/alarm.c display/clip.c display/glow.c display/music.c display/minigb_apu.c display/stats.c display/who.c display/known.c display/art.c display/looks.c display/font.c)
target_include_directories(nuggetpet_display PRIVATE ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(nuggetpet_display fwog_display_bsp hardware_flash hardware_sync hardware_dma hardware_spi hardware_adc)
# The emulator is not our code and has to be fast.
set_source_files_properties(display/game.c display/minigb_apu.c PROPERTIES COMPILE_OPTIONS "-O2;-w")
# stdio off UART0, linked at the bootloader's 0x10021000 app offset, and
# UF2/bin/map outputs. Every display app must call this.
fwog_display_app(nuggetpet_display
    VERSION 010
    DESCRIPTION "Nugget pet: a chibi princess or a gold nugget with moods, love notes, radio, a voice recorder and settings")

# The MP3 decoder is not our code and has to be fast.
file(GLOB HELIX ${CMAKE_CURRENT_LIST_DIR}/main/helix/*.c)
set_source_files_properties(${HELIX} PROPERTIES COMPILE_OPTIONS "-O2;-w;-fwrapv;-DHELIX_M0")
add_executable(nuggetpet_main main/main.c main/bottlenose.c main/notes.c main/starter.c main/starter_image.c main/radio.c main/acurite.c main/weather.c main/tuner.c main/songs.c main/jack.c main/meter.c main/load.c ${HELIX})
target_include_directories(nuggetpet_main PRIVATE ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(nuggetpet_main fwog_main_bsp hardware_flash hardware_sync hardware_dma hardware_pio hardware_clocks)
# The MP3 decoder needs 1.4 KB of stack in one function; the default is 2 KB in all.
target_compile_definitions(nuggetpet_main PRIVATE PICO_STACK_SIZE=0x1000)
# Carries the display firmware inside this UF2. With no argument it embeds
# this folder's own display app. Must come after target_link_libraries: the
# generated source needs fwog_main_bsp's include path.
fwog_embed_display_image(nuggetpet_main)
fwog_main_app(nuggetpet_main
    VERSION 010
    DESCRIPTION "Nugget pet main app carrying the matching display firmware")

# Recordings start at 4 MB in the display's flash, songs at 4 MB in main's.
add_custom_command(TARGET nuggetpet_main POST_BUILD COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/check_room.py
    $<TARGET_FILE_DIR:nuggetpet_main>/nuggetpet_display.bin 0x21000 $<TARGET_FILE_DIR:nuggetpet_main>/nuggetpet_main.bin 0)

cmake_minimum_required(VERSION 3.25)
project(default C)
# o alvo se chama "default": gera build/default.xex (o workflow envia esse arquivo)
add_executable(default
  source/main.c source/game.c source/sprites.c source/sprites2.c source/sprites3.c source/sprites4.c source/camp_bg.c source/title_bg.c source/online_bg.c source/pause_bg.c source/music.c source/music_data.c source/skill_screen.c source/platform_xbox360.c)
set_target_properties(default PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
target_include_directories(default PRIVATE source)
target_compile_options(default PRIVATE -O2 -Wall)
xsdk_add_xex(default NAME "Arthur")

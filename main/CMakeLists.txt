# 志恒 AI 伙伴：应用代码在 main/，生成的字体与小恒帧图在 main/gen/。
# 上游的 demo_*.c 硬件测试页保留在仓库里供参考，不再编译进应用。
idf_component_register(
    SRCS "main.c"
         "app_model.c"
         "ui.c"
         "gen/mascot_frames.c"
         "gen/zh_px_12.c"
         "gen/zh_px_24.c"
         "gen/zh_px_36.c"
         "gen/zh_px_48.c"
    INCLUDE_DIRS "."
    REQUIRES bsp esp_timer
)

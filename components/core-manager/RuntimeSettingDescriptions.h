#pragma once
#include <string_view>

// Descriptions document the frontend, not provider/core-specific settings.
inline const char* runtimeSettingDescription(std::string_view key){
    if(key.rfind("retrorun_mapping_button_",0)==0)return "Assigns a physical control to this emulated input. The core interprets console-specific buttons. Auto restores the inherited mapping.";
    if(key=="retrorun_aspect_ratio")return "Auto uses the aspect ratio reported by the core. Other values force a shape and may add borders. Pixel perfect scaling can take priority.";
    if(key=="retrorun_pixel_perfect")return "Scales the original image by whole-number steps for even pixels. This can leave borders; high-resolution content may not fit the display.";
    if(key=="retrorun_auto_save")return "Saves an automatic state on normal game exit, when supported by the core. This is separate from the game’s battery-backed saves.";
    if(key=="retrorun_auto_load")return "Loads the automatic save state at startup when available. Disable it to start from the game’s boot screen.";
    if(key=="retrorun_fps_counter")return "Shows the frontend frame-rate counter. Its reading alone does not prove that every game frame is rendered or that emulation is full speed.";
    if(key=="retrorun_analog_to_digital")return "Converts the selected analog stick into directional buttons. Forced modes keep conversion active with analog-aware cores. Off preserves native analog input.";
    if(key=="retrorun_audio_buffer")return "Audio frames per submitted block; -1 follows the core’s frame rate. Smaller blocks reduce buffering but may crackle; larger blocks can add delay.";
    if(key=="retrorun_audio_stable_buffer")return "Uses a longer GO2 audio queue to tolerate interruptions. It may reduce crackles at the cost of more audio latency.";
    if(key=="retrorun_swap_l1r1_with_l2r2")return "Exchanges the shoulder-button pair L1/R1 with L2/R2 for game controls. Useful when a game’s preferred triggers are hard to reach.";
    if(key=="retrorun_swap_sticks")return "Exchanges the left and right analog sticks for game input. It does not change the core’s own controller layout.";
    if(key=="retrorun_tate_mode")return "Rotates video and directional controls for vertical games. Auto follows detected orientation; reversed uses the opposite rotation.";
    if(key=="retrorun_loop_declared_fps")return "Paces the frontend loop using the core’s reported frame rate. This can change timing and performance; it is separate from the core’s frame-skip options.";
    if(key=="retrorun_mouse_speed_factor")return "Adjusts controller-driven mouse speed. Higher values move the pointer faster; it only affects games using this mouse input.";
    if(key=="retrorun_flycast_game_profile")return "Applies bundled per-game Flycast recommendations. Best performance favors speed; best validated uses reviewed settings. Disabled keeps your configuration.";
    if(key=="retrorun_runtime_backend")return "Selects the frontend runtime, independently of the core’s graphics plugin. GO2 is the native handheld backend; SDL2 requires its matching runtime binary.";
    return "";
}

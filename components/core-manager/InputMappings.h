#pragma once
#include <array>
namespace runtime_input {
struct Mapping {const char* key;const char* label;};
inline constexpr std::array<Mapping,19> mappings{{
    {"retrorun_mapping_button_up","D-pad up"},{"retrorun_mapping_button_down","D-pad down"},
    {"retrorun_mapping_button_left","D-pad left"},{"retrorun_mapping_button_right","D-pad right"},
    {"retrorun_mapping_button_a","A"},{"retrorun_mapping_button_b","B"},{"retrorun_mapping_button_x","X"},{"retrorun_mapping_button_y","Y"},
    {"retrorun_mapping_button_select","SELECT"},{"retrorun_mapping_button_start","START"},
    {"retrorun_mapping_button_l1","L1"},{"retrorun_mapping_button_r1","R1"},{"retrorun_mapping_button_l2","L2"},{"retrorun_mapping_button_r2","R2"},
    {"retrorun_mapping_button_l3","L3"},{"retrorun_mapping_button_r3","R3"},
    {"retrorun_mapping_button_f1","Function 1"},{"retrorun_mapping_button_f2","Function 2"},
    {"retrorun_mapping_button_hotkey","Hotkey"}
}};
inline constexpr std::array<const char*,28> buttons{{"DPadUp","DPadDown","DPadLeft","DPadRight","A","B","X","Y","START","SELECT","TopLeft","TopRight","TriggerLeft","TriggerRight","THUMBL","THUMBR","F1","F2","F3","F4","F5","F6","F7","F8","F9","F10","F11","F12"}};
}

/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
extern const char fmt_sbank_04i[12];

// parameter_maps
extern const uint8_t midi_cc_value_base_table[48];

extern const int16_t midi_cc_param_table[88];

// ui_text
extern const char str_multisbank[12];

extern const char str_default_arrangement[20];
extern const char str_int[4];
extern const char str_ext[4];
extern const char fmt_3i_space[4];
extern const char str_midiclock[12];

// parameter_and_system_tables
extern const uint8_t sound_param_type_table[240];

extern const char str_ttables_tuningn_txt[24];
extern const uint8_t knob_cc_table[184];
extern const char str_panel_test_title[16];
extern const char str_panel_test_phase0[20];
extern const char str_panel_test_press_btns[24];
extern const char str_panel_test_phase1[20];
extern const char str_panel_test_push_encs[28];
extern const char str_panel_test_phase2[24];
extern const char str_panel_test_turn_encs[28];
extern const char str_panel_test_phase3[24];
extern const char str_panel_test_turn_pots[24];
extern const char str_tests_aborted[16];
extern const char str_tests_passed[16];
extern const char str_restart_the[12];
extern const char str_sysex_utility[16];
extern const char str_msg72_processed[24];
extern const char str_single_sound_saved[20];
extern const char str_saved_n_of_m[20];
extern const char str_msg72_ignored[24];
extern const char str_switch_to_single_mode[28];

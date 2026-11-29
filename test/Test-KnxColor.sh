#!/bin/sh
# Host regressions; no connected bus or LED hardware is accessed.
set -eu
cd "$(dirname "$0")/.."
task_dir=$(mktemp -d "${TMPDIR:-/tmp}/neopixel-knx-color.XXXXXX")
trap 'rm -rf "$task_dir"' EXIT
"${CXX:-c++}" -std=c++17 -fsanitize=address,undefined -Isrc test/test_knx_color_control.cpp -o "$task_dir/codecs"
python3 test/test_ko_dispatch.py
"$task_dir/codecs"
case "$(uname -s)" in
  Darwin) task_strip=-Wl,-dead_strip ;;
  *) task_strip=-Wl,--gc-sections ;;
esac
"${CXX:-c++}" -std=c++17 -ffunction-sections "$task_strip" -I lib/OFM-NeoPixel/src -I lib/knx/src/knx   test/test_wrgb.cpp src/StripConfiguration.cpp lib/knx/src/knx/dpt.cpp lib/knx/src/knx/dptconvert.cpp   lib/knx/src/knx/bits.cpp lib/knx/src/knx/knx_value.cpp -o "$task_dir/native-output"
"$task_dir/native-output"
sh test/Test-PrimaryColor.sh
python3 test/test_segment_dimming.py
python3 test/test_scene_status.py
python3 test/test_cct_control.py
sh test/Test-CctFeedback.sh
sh test/Test-WrgbEffects.sh
python3 test/test_neopixel_scenes.py
python3 test/test_flash_persistence.py
python3 test/test_neopixel_studio.py
python3 test/test_neopixel_studio_persistence.py
python3 test/test_neopixel_studio_test_output.py
node --expose-internals test/test_ets_js_syntax.cjs
node test/test_effect_catalog.cjs
node test/test_neopixel_studio_ets.cjs
node test/test_neopixel_web_effects.cjs

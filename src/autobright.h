#pragma once

// Backlight follows the sun: day brightness by day, night brightness after sunset, faded through twilight.
// The sun's position is computed on the board from the date and time (NTP) and the home location (read once from
// Home Assistant and stored): no daily polling. Without time or location the fixed (day) brightness stays.
void autoBrightTick();

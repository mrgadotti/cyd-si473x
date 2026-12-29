#pragma once

// The SLEEP key: stops the ESP32 (light sleep) while the SI473x goes on playing.

// Returns after a touch or the encoder woke it. The screen to freeze must be the one in the g_ flags.
void radioSleep();

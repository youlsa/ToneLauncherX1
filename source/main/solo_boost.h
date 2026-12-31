#ifndef _SOLO_BOOST_H
#define _SOLO_BOOST_H

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

// Raises the global volume for a solo. Every preset has its own amount, and remembers if it was on.
// For use by one task at a time
bool solo_boost_is_on(void);

// returns false if there is no room left to get louder
bool solo_boost_set(bool is_on);

// The boost is remembered, as the power can go while it is on and the pedal keeps its louder volume
void solo_boost_load(void);
esp_err_t solo_boost_save(void);                    // for use by the control task
void solo_boost_pedal_connected(void);
void solo_boost_volume_received(float volume);      // from the pedal
void solo_boost_send_failed(void);                  // the volume didn't reach the pedal

void solo_boost_track(uint32_t preset, uint32_t time_ms);   // call it regularly while the pedal is connected
int solo_boost_get_amount(void);            // db. Of the boost that is on, or else the one of the current preset
void solo_boost_next_amount(void);          // of the current preset, only while it is off

#endif

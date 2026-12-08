/*
 * heat_indicator.h - The heater-power colour scale.
 *
 * Was also the heater element ("resistor") with heat rays above the
 * face; that was dropped with the baby pictures (2026-12-08: staff read
 * the rays as hair). What's left is the palette the bargraph's lit
 * segments use (panel.c), per direction:
 *   0%   grey       (matches the icon "off" grey - idle)
 *   20%  light grey
 *   40%  dark red
 *   60%  red
 *   80%  dark orange
 *   100% orange     (full power)
 * linearly interpolated between the stops.
 */
#ifndef HEAT_INDICATOR_H
#define HEAT_INDICATOR_H

#include <stdint.h>

uint16_t heat_color_for_percent(uint8_t percent);

#endif /* HEAT_INDICATOR_H */

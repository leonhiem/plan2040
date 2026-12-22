# Babywarmer — instructions for use (DRAFT)

> **Draft, 2026-11-24, firmware plan2040 `babywarmer`.** Written from the
> firmware's behaviour (the guard, the alarms, the boot script) and the
> list IEC 60601-2-21:2020 201.7.9.2.2 a)–n) requires. Not yet reviewed by
> a clinician. **TODO** marks facts only the hardware or a measurement can
> give. The table at the end maps each IEC item to its section here.

---

## 1. Warnings — read before use

- **Watch the baby, not only the warmer.** Check the baby's temperature
  yourself, with a separate thermometer, at regular intervals. Never leave
  a baby unattended under the warmer. *(IEC a)*
- **Only trained staff**, working under the direction of a qualified
  medical professional who knows the risks and benefits of radiant
  warmers, may use this warmer. *(IEC n)*
- **The warmer cannot tell fever from cold.** A baby with fever can have a
  cool skin while the core is hot, and a cold baby can also have a cool
  skin. In both cases the warmer heats more. Check the baby's core
  temperature separately. *(IEC l)*
- **Never use a rectal temperature to control the heater.** Use only the
  skin sensor, on the skin, as described in section 4. *(IEC k)*
- **If the skin sensor comes off the baby,** the warmer no longer measures
  the baby. It notices most of these cases (section 8, "CHK"), but not
  all: a sensor lying on the mattress under the heater warms up like a
  baby and is **not** detected. Check the sensor every time you check the
  baby. *(IEC g)*
- **Extra heat sources can overheat the baby:** phototherapy lamps, heated
  mattresses, sunlight on the cot, a warm room. The warmer only lowers its
  own heat; it cannot cool the baby. *(IEC i)*
- **Air movement changes the baby's heat balance:** fans, open windows,
  air conditioning. The warmer compensates, within its limits; move the
  cot out of draughts. *(IEC m)*
- **No flammable gases or liquids** near the warmer: no flammable
  anaesthetics, and do not use flammable cleaning fluids (alcohol sprays)
  while the heater is on. *(IEC j)*
- **Other equipment connected to the baby** (monitors, pumps) must be
  electrically safe; the baby may not be isolated from earth.
  **TODO:** confirm the sensor's applied part type (B or BF) with the
  hardware. *(IEC d)*
- **The distance between the heater and the mattress** must be
  **TODO cm** (measured from the heater's front glass to the mattress top).
  Closer makes the heat on the baby stronger and uneven; further makes it
  weaker, and the warmer works harder. Keep the mattress flat and
  horizontal: a tilted mattress gets uneven heat. *(IEC b, h)*
- **Power failure:** the alarm sounds continuously while the power is off
  (until its reserve is empty). When the power returns **within 10
  minutes**, the warmer carries on with its settings: the mode, the
  setpoint and the manual power; in
  auto mode it warms up again. After a longer interruption it starts
  **in auto mode, setpoint 35.0 °C**: set it again. Switching the
  warmer off and on works the same way. **Within 5 minutes of a warm-up
  or of CHK (safe heating)**, switching off and on, or pressing MANUAL
  twice, does not start a new warm-up: the warmer heats moderately (CHK,
  one beep) until the skin is plausible, so heat doesn't pile up.
  After any power interruption,
  check the baby and the settings. **TODO:** how long the reserve sounds
  the alarm.
- **Do not hang anything on the heater head or its column.** **TODO:**
  maximum loads for any brackets or accessory mounts. *(IEC f)*
- **TODO, if the cot has side panels:** check their latches before every
  use, so the baby cannot fall. *(IEC e)*

## 2. Intended use

The babywarmer is a radiant warmer for newborn babies. It keeps a baby's
skin at a temperature the nurse sets (**auto mode**), or gives a fixed
heat the nurse chooses (**manual mode**). It is for use in a delivery
room, a neonatal unit or a ward, in a room of 18–30 °C.

## 3. The controls and the display

| Button | Auto mode | Manual mode |
|---|---|---|
| **MANUAL** | switch to manual | switch to auto |
| **UP / DOWN** | setpoint to the next of .0 .2 .4 .5 .6 .8 (e.g. 36.4 → 36.5 → 36.6); hold to repeat (35.0 → 37.0 in about 2 s) | heater power ±5 %; hold to repeat |
| **MUTE** | silence the buzzer for 1 minute; answer "check the baby" | same |
| **LAMP** | light on/off | same |
| **START** | the APGAR clock on the screen: press to start, press to pause (the time blinks), press to continue; hold 2 s to reset to 00:00 | same |

| Display | Shows |
|---|---|
| Big digits | the baby's skin temperature. **Blinking:** the reading is not trusted (section 8), or in auto the skin is 0.5 °C or more above or below the setpoint (it stops at 0.3 °C or less; below only once the warmer has reached the setpoint, not while warming up or in the 10 minutes after the setpoint is changed). **SEn, blinking:** the skin sensor can't be read: unplugged, or its cable broken or shorted. |
| Small digits | auto: the setpoint (also while CHK is lit; the bar shows the power); manual: the heater power in %. |
| Bar | the heater power. |
| Screen | the same, larger, with the APGAR clock; a face for the skin temperature against the setpoint (cold, normal, hot; hot only above 35.5 °C), none in manual mode or while the reading isn't trusted. |

| LED | Meaning |
|---|---|
| AUT / MAN | auto / manual mode |
| WARM | warming up (auto, at full warm-up power: the heater's own short warm-up, then the baby's) |
| LOW | skin more than 1 °C below the setpoint (auto only; no sound) |
| HIGH | skin more than 1 °C above the setpoint and above 35.5 °C (auto only) |
| CHK | a sensor problem: with the buzzer, the skin reading is not trusted; without, the room sensor is faulty |
| FAIL | heater fault |
| Alarm LED | an alarm is on (stays on while the buzzer is muted) |

## 4. Placing the skin sensor

**TODO: confirm with a clinician and the sensor's own instructions.**
*(IEC c)*

1. Put the baby on its back, in the middle of the mattress.
2. Put the sensor on the skin of the **abdomen, over the liver** (right
   upper belly), facing the heater. Not under the baby, not on a bone, not
   under a blanket or nappy.
3. Cover it with the reflective patch, so it measures the skin and not the
   heater's radiation.
4. Check it is still in place every time you check the baby.

## 5. Starting

1. Place the skin sensor on the baby first (section 4).
2. Switch on. The display shows all segments for a moment (lamp test).
   The warmer starts in **auto mode**, setpoint **35.0 °C**, and warms up
   at once (unless it was switched off less than 10 minutes ago: then it
   carries on as before, section 1, "Power failure").
3. Check the setpoint on the small display, and change it with UP/DOWN if
   needed (section 6).
4. To pre-warm the cot without a baby, press **MANUAL** for manual mode
   (section 7): in auto, a sensor not on a baby is noticed after 5 minutes
   and alarms (section 8, CHK).

## 6. Auto mode

The warmer keeps the baby's skin at the setpoint:

- **Heater warm-up:** when the heater has been off for 5 minutes or more,
  it first runs at 80 % for 60 seconds to warm itself up (WARM lit), also
  when the skin is already close to the setpoint, and also in the
  "sensor" fallback (section 8).
- **Warm-up:** WARM lit, 80 % power until the skin is within 3 °C of the
  setpoint. Then the heater pauses for 45 seconds, so that the heat already
  in the mattress shows. After that the warmer controls the skin
  temperature, adjusting the power every second.
- **Setpoint:** 30.0–37.0 °C, in steps of at most 0.2 °C: .0 .2 .4 .5 .6 .8 (default 35.0). Hold UP or
  DOWN to change it quickly.
- **Raising the setpoint** with the baby more than 3 °C below it starts a
  new warm-up.
- The power in auto mode can be up to 100 %.

## 7. Manual mode

The heater gives the power you set, 0–80 % in steps of 5 %, whatever the
baby's temperature. **Nothing watches the baby's temperature for you in
manual mode:** no HIGH or LOW alarm, and the skin sensor doesn't cut the
heater. Every switch to
manual starts at 10 %.

**Check the baby:** above 25 % for 12 minutes, the warmer sounds the alarm
and asks you to check the baby. Check the baby and press **MUTE**: the 12
minutes start again. Not answered within 3 minutes, **the heater goes
off** until you press MUTE. Turning the power down to 25 % or less, or
switching to auto, also ends it.

## 8. Alarms

**Look** (LED only), **one beep** (when it starts, alarm LED), **beeps**
(a short beep every 5 seconds, alarm LED) or **sound** (continuous buzzer,
alarm LED). MUTE silences the beeps and
the buzzer for 1 minute; the LED stays on. If the cause is still there
after that minute, they sound again.

| You see | Meaning | What to do |
|---|---|---|
| LOW, big digits blinking, no sound | auto: skin 1 °C or more below the setpoint (the blinking starts at 0.5 °C) | Check the baby and the sensor; look for draughts. LOW makes no sound, on purpose. |
| HIGH + beeps | auto: skin 1 °C above the setpoint, and above 35.5 °C | Check the baby: fever? Another heat source (sunlight, phototherapy)? |
| HIGH + buzzer | auto: skin 2 °C above the setpoint, and above 35.5 °C | Same, now. |
| CHK + one beep, big digits blinking SEn | auto: the skin sensor can't be read (unplugged, cable broken or shorted). **The warmer now heats by itself**, a little under what usually holds the setpoint in this room. | Plug the sensor in, check its cable and connector. The warmer returns to normal by itself within seconds of a good reading. |
| CHK + one beep, big digits blinking | auto: the skin reading isn't trusted: it fell suddenly, stayed far below the setpoint, or didn't rise during the warm-up. **The warmer now heats by itself**, a little under what usually holds the setpoint in this room. | **The sensor has probably come off the baby.** Put it back (section 4). The warmer returns to normal by itself, 2 minutes after the reading is within 3 °C of the setpoint. |
| CHK + buzzer, big digits blinking SEn | skin and room sensors both unreadable; the warmer has gone to manual, at a power for the last room temperature seen | Check the sensor cables. Adjust the power with UP/DOWN as in manual mode, and check the baby often. Auto mode returns by itself when the sensors answer. |
| CHK (look), big digits normal | auto: the room sensor is faulty | The warmer goes on controlling the skin, with an estimate of the room. Have it repaired. |
| Buzzer, manual mode | check the baby (section 7) | Check the baby, press MUTE. |
| FAIL + buzzer | no heater current while switched on (element, fuse) | Check the baby; use another warmer; have it repaired. |
| FAIL + buzzer | current while switched off (stuck switch): **the heater is cut off** by its safety relay | Use another warmer; have it repaired. The heater stays off until the warmer is switched off and on again; do not use that to go on. |

A skin above the setpoint but at 35.5 °C or below gives no HIGH alarm
and no hot face: it isn't dangerous. With a low setpoint the big digits
still blink (0.5 °C above).

Independent of all of the above, a separate safety relay cuts the heater
when the skin is more than 3 °C above the setpoint.

## 9. Cleaning and maintenance

**TODO:** cleaning agents allowed (non-flammable, section 1), how to clean
the sensor, the service interval, and the yearly check of the heater
current and the alarms.

## 10. Technical data

| | |
|---|---|
| Setpoint | 30.0–37.0 °C; stops .0 .2 .4 .5 .6 .8 (at most 0.2 °C apart) |
| Manual power | 0–80 %, steps 5 % |
| Auto power | up to 100 % |
| Alarms | ±1 °C beeps, ±2 °C continuous; manual check after 12 min above 25 %, heater off 3 min later |
| Room | 18–30 °C |
| Skin temperature accuracy | **TODO** (after calibration; IEC: ±0.3 °C at 30–42 °C) |
| Irradiance at the mattress | **TODO** (IEC: at most 60 mW/cm², near-IR at most 10; gap f) |
| Heater–mattress distance | **TODO** |
| Mains, heater power, fuse | **TODO** |

## IEC 60601-2-21 201.7.9.2.2: where each item is

| Item | Subject | Here |
|---|---|---|
| a | watch the baby independently, never unattended | §1 |
| b | heater–mattress distance | §1 (TODO value), §10 |
| c | sensor position and attachment | §4 (TODO clinician) |
| d | other equipment electrically safe | §1 (TODO applied part type) |
| e | barrier latches | §1 (TODO, if any) |
| f | maximum loads | §1 (TODO) |
| g | sensor detached | §1, §8 |
| h | mattress tilt | §1 |
| i | other heat sources | §1 |
| j | flammable gases and liquids | §1 |
| k | no rectal control | §1 |
| l | fever vs hypothermia | §1 |
| m | air movement | §1 |
| n | trained staff | §1 |

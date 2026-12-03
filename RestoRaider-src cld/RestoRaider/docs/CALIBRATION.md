# Calibration: where each number comes from

Source material: the user's screenshots of the reference app's profile editor, and two ARC Raiders
frames at 2559x1439. Anything not listed here is not measured and is marked as such.

## Gamma / contrast / vibrance endpoints (from the reference screenshots)
| Profile in reference | Gamma | Contrast | Vibrance | Used by Resto Raider as |
|---|---|---|---|---|
| Normal (1) | 1.00 | 1.00 | 50 | **bright endpoint** (outdoors, minimum) |
| Bright (2) | 1.50 | 1.10 | 60 | not used (between endpoints) |
| Brighter (3) | 2.00 | 1.10 | 70 | **dark endpoint** (Metro, maximum) |

The user specified: maximum in the Metro, minimum when outside. So gamma runs 1.00 to 2.00,
contrast 1.00 (bright) to 1.10 (dark), vibrance 50 to 70 (only stored; see README, not applied).
Interpolation between the endpoints is linear, as before.

## Scene brightness calibration
* `cal_dark = 10`: the Metro frame's HUD-free sample reads a median of 4 to 9 per zone (weighted 6.3).
  Anything at or below 10 maps to 0 % (dark endpoint).
* `cal_bright = 180`: **NOT calibrated.** No bright outdoor reference was provided, so this is a
  placeholder. Outdoor frames above 180 map to 100 % (bright endpoint). Send one outdoor screenshot
  and this value should be set from it.

## Sampling layout (HUD exclusion), measured on the Metro frame
| Layout | Bottom-left | Bottom-right | Weighted brightness |
|---|---|---|---|
| Original (5 % inset) | 85 (on health bar) | 10 (on weapon panel) | **19.8** |
| HUD-safe (8 % / 80 %, 62 % height) | 5 | 9 | **6.3** |

The 19.8 value was driven almost entirely by the health bar. A real room reads 4 to 10.
`lowRegionYPercent` (40-80) moves the two bottom zones up or down if a different HUD or a
different resolution needs it.

## Smoothing (chosen to meet "smooth, no instant changes, responsive in dark rooms")
* 3-sample median in time: removes single-frame flashes.
* EMA, rise time constant 3.0 s (getting brighter), fall time constant 1.5 s (getting darker).
* Rate limit 20 % per second.
* Output deadband: gamma 0.02, contrast 0.01, vibrance 0.5. Only values past the deadband are written.
These are reasoned defaults. They have NOT been tuned on hardware; the user should judge the
feel in-game and the values can be changed in settings.ini.

## Game gate
Process check every 2 s by exact executable name `PioneerGame.exe`. Auto-brightness is active only
when the user's switch is on, the game is running and the display/capture backend works. Exit
restores the original ramp on the next poll (at most 2 s after the game closes).

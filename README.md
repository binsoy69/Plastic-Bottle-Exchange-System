# Plastic Bottle Exchange System

Arduino Uno firmware for a prototype that detects a deposited bottle, weighs
it, routes it to an accept or reject bin, and dispenses a calibrated water
reward for an accepted bottle.

The firmware follows the process described in methodology revision 9. This
first implementation uses weight-only matching. It compares the measured mass
with the calibrated empty-bottle ranges for 290 mL, 500 mL, and 1 L bottles,
but it cannot independently confirm bottle size. A partially filled smaller
bottle may have the same mass as an empty larger bottle. Add an independent
size sensor, such as a VL53L1X-based mechanism, before treating size and
fill-state classification as fully validated.

## Hardware and wiring

| Component | Arduino Uno connection | Notes |
| --- | --- | --- |
| Bottle IR sensor | OUT to D2 | Configured active-LOW |
| HX711 | DT to D3, SCK to D4 | Load-cell amplifier |
| Buzzer | Signal to D5 | Active buzzer with active-LOW trigger |
| Pump relay | IN to D6 | Configured active-HIGH |
| Cup IR sensor | OUT to D7 | Configured active-LOW |
| Pusher servo | Signal to D8 | Transfers the weighed bottle |
| Accept/right servo | Signal to D9 | Routes a valid bottle to storage |
| Reject/left servo | Signal to D10 | Routes an invalid bottle to ejection |
| I2C LCD | SDA to A4, SCL to A5 | 16x2 display at address `0x27` |

Do not power three servos or the water pump from the Arduino's onboard 5 V
output. Use appropriately rated external supplies and connect their grounds to
Arduino GND. Keep pump wiring and all water-carrying components physically
separated from the Arduino, relay signal wiring, and other exposed electronics.
Use a normally-open relay contact so the pump remains off when relay power or
control is lost.

## Required Arduino libraries

- `Servo` by Arduino
- `HX711` by bogde
- `LiquidCrystal_I2C`
- `Wire`, included with the Arduino AVR core

All sketches target `arduino:avr:uno`. The load-cell, weight-profile, servo-angle,
and dual-IR calibration sketches use 115200 baud; the main firmware and other
test sketches use 9600 baud.

## Firmware

Open
`firmware/Plastic_Bottle_Exchange_System/Plastic_Bottle_Exchange_System.ino`
in the Arduino IDE. All wiring, calibrated values, sensor polarity, servo
angles, and timing parameters are kept in the adjacent `Config.h`.

The firmware starts with the pump forced off. If any required calibration flag
is false or a configured value is unsafe, the LCD displays
`Calibration Required`, the servos remain unattached, and sorting and
dispensing stay disabled.

Once configured, the transaction sequence is:

1. Confirm that the intake is clear and tare the empty weighing platform.
2. Debounce bottle presence and wait for the bottle to settle.
3. Average multiple HX711 readings and require a stable measurement.
4. Require the stable measurement to be at or below the calibrated maximum
   safe pusher weight. An overweight or unverified bottle must be removed
   manually; no servo moves.
5. Accept only a weight that matches exactly one non-overlapping profile.
6. Move the pusher, return it home, then operate the selected routing servo.
7. For an accepted bottle, wait up to 30 seconds for the cup sensor.
8. Run the pump for the calibrated duration and stop immediately if the cup is
   removed.
9. Require the bottle IR sensor to clear before taring and accepting another
   transaction.

The accepted bottle is already routed to storage before the controller waits
for a cup. If the cup wait times out, the water reward is cancelled. Readable
Serial messages report measurements, decisions, routes, timing, and errors.

## Required calibration order

Complete calibration with the assembled mechanism. Copy the printed results
into `Config.h` only after each check passes.

### 1. Load-cell factor

Upload `tests/Load_Cell_Calibration/Load_Cell_Calibration.ino`.

1. Clear the platform and follow the Serial prompts to tare.
2. Place a known calibration mass on the platform.
3. Enter its mass in grams.
4. Confirm that verification error is within +/-2 g.
5. Copy the printed `LOAD_CELL_CALIBRATION_FACTOR`.

Set `LOAD_CELL_CALIBRATED` to `true` only after verification passes.

### 2. Empty-bottle weight profiles

Open `tests/Weight_Profile_Calibration/Weight_Profile_Calibration.ino`, copy in
the verified load-cell factor, and set its local
`LOAD_CELL_FACTOR_CONFIGURED` flag to `true`.

The sketch first collects five stable empty-bottle samples for each nominal
class. It then asks for five placements of a reference load representing the
heaviest load that the pusher can safely move. The reference load is never
pushed by the calibration sketch. The recommended `MAX_SAFE_BOTTLE_WEIGHT_G`
is the lowest stable reference measurement minus a 5 g safety margin.

The sketch reports the minimum, maximum, mean, spread, and applied margins and
prints the three `WEIGHT_PROFILES` entries and the maximum-safe-weight value.
Do not enable `WEIGHT_PROFILES_CALIBRATED` if the recommended ranges overlap.
Do not enable `MAX_SAFE_WEIGHT_CALIBRATED` if the safe limit is invalid or
below any recommended bottle-profile maximum.

Use clean, dry, representative bottles from the same types intended for formal
testing. More samples should be collected if bottle manufacturing variation is
high.

### 3. Servo angles

Upload `tests/Servo_Angle_Calibration/Servo_Angle_Calibration.ino`. No servo is
attached or moved at startup.

Typical command sequence:

```text
select pusher
attach 90
+1
-5
sethome
goto 120
confirm
setaction
test
confirm
print
```

Repeat for `accept` and `reject`. Small `+1`, `-1`, `+5`, and `-5` commands move
immediately. A `goto` movement greater than 10 degrees requires `confirm`.
Use `detach` before making mechanical adjustments. Copy all printed home and
action constants into `Config.h`, then set `SERVO_ANGLES_CALIBRATED` to `true`.

Never force a servo against a mechanical stop, paddle, bottle, or enclosure.

### 4. Bottle and cup IR sensors

Upload `tests/Dual_IR_Sensor_Test/Dual_IR_Sensor_Test.ino`. Confirm that:

- The bottle sensor reports `DETECTED` only when a bottle is correctly seated.
- The cup sensor reports `DETECTED` only when a container is under the outlet.
- The debounced state remains stable under expected lighting.

Adjust each sensor module's threshold potentiometer if needed. If a module uses
active-HIGH output, change its polarity in `Config.h`. Set
`IR_SENSORS_CALIBRATED` to `true` only after both sensors are reliable.

### 5. Pump duration and water volume

Upload `tests/Pump_Volume_Calibration/Pump_Volume_Calibration.ino`. The pump
does not start automatically.

For each trial:

```text
run 3000
confirm
volume 250
```

Replace the example duration and measured volume with the actual values. A cup
must be detected before `confirm`, and removing it stops the pump. Perform at
least three trials, then calculate the selected reward:

```text
target 250
```

Copy the printed `PUMP_ON_TIME_MS` value into `Config.h`. It must not exceed
`MAX_PUMP_ON_TIME_MS`. Set `PUMP_CALIBRATED` to `true` only after repeated
graduated-cylinder measurements meet the study's selected volume tolerance.

### 6. Integrated dry run

Upload
`tests/Integrated_Machine_Diagnostic/Integrated_Machine_Diagnostic.ino`.
This sketch leaves the pump off and all servos detached at startup. Use
`status`, `tare`, `weight`, `lcd`, and `beep` for non-motion checks. Actuator
commands are explicit:

```text
servo pusher 90
detach
pump 1000
confirm
cancel
```

The diagnostic pump command requires the cup sensor and is limited to five
seconds.

## Enabling the main firmware

After copying all verified values, set these flags in `Config.h`:

```cpp
constexpr bool LOAD_CELL_CALIBRATED = true;
constexpr bool WEIGHT_PROFILES_CALIBRATED = true;
constexpr bool MAX_SAFE_WEIGHT_CALIBRATED = true;
constexpr bool SERVO_ANGLES_CALIBRATED = true;
constexpr bool IR_SENSORS_CALIBRATED = true;
constexpr bool PUMP_CALIBRATED = true;
```

Before uploading, inspect the configured weight ranges for overlap, confirm
that every profile is at or below `MAX_SAFE_BOTTLE_WEIGHT_G`, check servo
angles for mechanical safety, and verify the pump time uses milliseconds.

## Compile checks

From PowerShell with `arduino-cli` available:

```powershell
arduino-cli compile --fqbn arduino:avr:uno firmware/Plastic_Bottle_Exchange_System
Get-ChildItem tests -Directory | ForEach-Object {
  arduino-cli compile --fqbn arduino:avr:uno $_.FullName
}
```

After compilation, complete the methodology's 18 controlled bottle trials and
at least 30 consecutive transaction cycles. Include weights below, equal to,
and above the safe limit; unstable and unavailable scale readings; a removed
bottle; no matching range; cup arrival; cup timeout; cup removal during
dispensing; a blocked intake; and reset recovery. Confirm that no servo moves
for an overweight or unverified bottle and that the pump never runs during
rejection or an error.

## Current limitations

- Weight alone cannot reliably distinguish bottle size and fill condition.
- There are no position sensors to confirm that a servo reached its target.
- There are no route-jam or full-bin sensors.
- Serial output is readable diagnostic text rather than CSV or SD-card data.
- A cup timeout occurs after the accepted bottle has already entered storage.

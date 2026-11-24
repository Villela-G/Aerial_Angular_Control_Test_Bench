| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-10-27 |

# Arm angle controller (`APP_PID_CONTROL`)

**Runs**: closes the loop on the arm angle with a PID controller in one of
three forms chosen from the menu, streaming `<mode>,tick,angle,error,P,I,D,u` (mode
P positional, V incremental, A course structure), after a two-point
calibration of the arm encoder.
**Firmware**: `feat/pid-incremental`, built with `APP_MODE APP_PID_CONTROL`.
**Hardware**: NUCLEO-F401RE, ESCs on PA7 (right) and PB0 (left), arm encoder
on TIM5 (PA0/PA1), propellers **on**, arm free to move.

## Purpose

First closed-loop experiment of V1: verify the sign of the loop, find a Kp that
holds the arm near a setpoint, then a Ki that removes the steady-state error,
then a Kd that damps the response, and record the responses for the digital
control course.

Controller structure (one 10 ms step). The three PID forms live in
`Core/Src/ctrl_pid.c` behind the `controller_t` interface of
`Core/Inc/controller.h` (ADR-0008); `main.c` only calls `ctrl->step()` in the
tick and `ctrl->reset()` at engagement. The forms share the error, the
gains and the output bound; the menu picks one per run (`ctrl` points to
`ctrlPidPositional`, `ctrlPidIncremental` or `ctrlPidAula`), so the students
can compare them on the same bench. The constants `PID_*` are in `ctrl_pid.h`.
Choosing the controller at run time deviates from the compile-time rule of
ADR-0003, by decision of the owners on 2026-09-22.

- **Positional** (`pidStepPositional()`): `u = Kp e + i + d`, integrator
  `i += Ki Ts e_i` clamped to `±PID_LIM_INT`, with `e_i` zeroed when it would
  push further into the side where `u` saturated on the previous tick
  (one-sided freeze, the anti-windup). `Ki = 0` gives a PD.
- **Incremental** (`pidStepIncremental()`), the velocity form, the difference
  equation of the discrete PID: each tick computes the increment `du` and
  accumulates it on the saturated output, so there is no integrator state and
  no anti-windup logic. Steps 3-5 and 9 below describe this form.
- **Course structure** (`pidStepClassroom()`, menu option 2, tag `A`): the
  PID of the control course (Aula 6), `C = P(1 + I/Ti + Td D)` with the
  integral by Tustin and the derivative by backward rectangular on the
  **error**, unfiltered: `du = Kp (e[k] - e[k-1]) + Ki Ts/2 (e[k] + e[k-1]) +
  Kd/Ts (e[k] - 2 e[k-1] + e[k-2])`, `u[k] = sat(u[k-1] + du)`, with `Kp = P`,
  `Ki = P/Ti`, `Kd = P Td`. Same gains `PID_*` as the other two. Differences
  to watch: the integral averages two errors; a setpoint step kicks `u`
  through D (the `V` form has no kick, D is on the measurement); encoder
  quantization reaches D unfiltered, so `PID_KD` may need to be lower here.

1. Reference saturation: the setpoint is clamped to `±PID_REF_LIM_DEG`.
2. Error = `PID_DIRECTION * (setpoint - angle)`, so a positive `u` always
   raises the angle once the sign check passed. The angle comes from the
   encoder line fitted at engagement (see "Encoder calibration").
3. P enters as a difference: `Kp * (e[k] - e[k-1])`.
4. I enters as the integral increment: `Ki * Ts * e[k]`. No Ki fade: the
   reference design fades Ki on rate axes only. `Ki` must stay above 0: with
   `Ki = 0` the increment carries no memory of the absolute error and `u`
   drifts to an undefined offset (the incremental form has no pure P).
5. D enters as a difference too, `d[k] - d[k-1]`, with `d[k]` from steps 6-8.
6. D on the **measurement**, not on the error: raw rate
   `d_raw = -PID_DIRECTION * (angle[k] - angle[k-1]) / Ts`. The setpoint never
   enters, so a reference step or impulse gives no derivative kick; the arm
   itself cannot jump, so the term stays finite. With a constant setpoint this
   equals the derivative of the error.
7. First-order low-pass on the derivative (not on the angle, so P and I keep
   the raw error): `d_f += alpha * (d_raw - d_f)`, `alpha = Ts / (Ts + tau)`,
   `tau = 1 / (2 pi PID_D_FC_HZ)`. It smooths the encoder quantization: one
   count is 0.075° (see "Encoder calibration"), a single count flip in one
   tick is 7.5°/s and would hit the output with `Kd * 7.5` unfiltered,
   `Kd * alpha * 7.5` filtered.
8. `d = Kd * d_f`, clamped to `±PID_LIM_D` (safety net for a count glitch).
9. Increment and accumulation: `du = Kp (e[k] - e[k-1]) + Ki Ts e[k] +
   (d[k] - d[k-1])`, `u[k] = u[k-1] + du`, bounded to `±PID_U_MAX`
   (`PID_MAX_ACTION - PID_BASE_ACTION`). The **saturated** `u[k]` is what is
   stored as `u[k-1]` for the next tick: while the output sits at the bound
   the accumulation stops there, nothing builds up beyond the actuator range,
   and the controller leaves the bound as soon as `du` changes sign. This is
   what replaces the anti-windup freeze and the integrator clamp of the
   positional form; storing the unsaturated value would bring the windup back.
10. Motors: right = base + u, left = base - u, each clamped to
    `[PID_IDLE_ACTION, PID_MAX_ACTION]` (safety net only).
11. Engagement reset: the state of both forms (`i`, flags; `u[k-1]`,
    `e[k-1]`, `d[k-1]`) and the derivative filter are zeroed and the current
    angle is taken as `angle[k-1]` when the controller starts, never during a
    run. The first tick of the incremental form gives `du = (Kp + Ki Ts) e[0]`,
    the same start as the positional one.

Encoder calibration (`encoderCalibrate()` in `Core/Src/arm_encoder.c`, before
the loop, ADR-0011): the scale is nominal, 1600 counts per turn of the
encoder shaft × 3:1 pulley = 4800 counts per arm turn, 0.075°/count. The arm
is held at the -45° stop and B1 pressed, then at the +45° stop and B1
pressed. The two counts give the zero (their midpoint), the sign ("positive
angle" is the +45° side whatever the counting direction of the encoder) and
the measured stop angle, half the span × 0.075°. The stops are not exactly
at 45°: on 2026-10-26 they were at ±45.3° to ±45.5° (1208 to 1213 counts
apart). A stop more than 2° away from 45° (arm not at the stops, encoder
losing counts or dead) is refused: the console prints
"Enc mediu +-<deg> graus. De novo." and asks for the two points again. One
line `C,c_neg,c_pos,dpc,stop` is printed (`dpc` = signed degrees per count ×
10000, ±750; `stop` = measured stop angle × 100) to record each run. Runs
before this change (ADR-0006) fitted the scale to ±45° and are 0.7 % to 2 %
off: `angle_new = angle_old × 750 / |dpc|`. Angles of `APP_ENCODER_GT` logs
read with 1600 counts per turn are three times too large (the pulley).

```mermaid
---
config:
  layout: elk
---
flowchart TB
  ref["setpoint (deg)<br>PID_SETPOINT_DEG"]
  refsat["reference saturation<br>±PID_REF_LIM_DEG"]
  enc["TIM5 counts → angle θ<br>(counts − zero) · ±0.075°<br>zero from the ±45° stops"]
  err["e = DIR · (r − θ)"]
  subgraph P ["P as a difference (incremental form)"]
    p["Kp · (e[k] − e[k−1])"]
  end
  subgraph I ["I as the increment (incremental form)"]
    integ["Ki · Ts · e[k]"]
  end
  subgraph D ["D on the measurement"]
    diff["d_raw = −DIR · (θ[k] − θ[k−1]) / Ts"]
    lpf["1st-order LPF<br>d_f += α · (d_raw − d_f)"]
    kd["d = Kd · d_f"]
    dclamp["clamp ±PID_LIM_D"]
    ddiff["d[k] − d[k−1]"]
    diff --> lpf --> kd --> dclamp --> ddiff
  end
  sum["du = P + I + D"]
  acc["u = u[k−1] + du"]
  usat["output saturation ±PID_U_MAX"]
  mix["right = base + u<br>left = base − u"]
  esc["Motor_SetDutyCycle"]
  reset["engagement reset (2nd B1)<br>u[k−1] = e[k−1] = d[k−1] = 0<br>θ_prev = θ, d_f = 0"]
  ref --> refsat --> err
  enc --> err
  enc --> diff
  err --> p
  err --> integ
  p --> sum
  integ --> sum
  ddiff --> sum
  sum --> acc --> usat --> mix --> esc
  usat -. saturated u stored as u[k−1] .-> acc
  reset -.-> acc
  reset -.-> lpf
```

Filter corner and its cost (Ts = 10 ms, Nyquist 50 Hz):

| `PID_D_FC_HZ` | tau | alpha | delay ≈ tau | kick per count flip at Kd = 1 (0.075°/count) |
|---|---|---|---|---|
| 5 Hz | 31.8 ms | 0.239 | 32 ms | 1.8 |
| 10 Hz (default) | 15.9 ms | 0.386 | 16 ms | 2.9 |
| 20 Hz | 8.0 ms | 0.557 | 8 ms | 4.2 |

## Prerequisites

- ESCs already calibrated to the 1–2 ms window, or calibrate them from menu
  option 3 (propellers off, ESCs unpowered when it starts; it returns to the
  menu).
- The arm free to reach its -45° and +45° stops (the encoder calibration
  points).
- `Core/Src/main.c`: `#define APP_MODE APP_PID_CONTROL` (or `-DAPP_MODE=2`);
  in `Core/Inc/ctrl_pid.h` the constants: `PID_SETPOINT_DEG`, `PID_KP`, `PID_KI`, `PID_KD`,
  `PID_D_FC_HZ`, `PID_LIM_D`, `PID_BASE_ACTION`, `PID_IDLE_ACTION`,
  `PID_MAX_ACTION`, `PID_DIRECTION`, and `PID_LIM_INT` for the positional
  form. In the incremental form `PID_KI` must stay above 0 (it has no pure P
  mode); `PID_KD 0.0f` reproduces the PI exactly in both. `PID_TS_S` must
  stay equal to the TIM2 period (0.01 s); it is not a tuning knob, scaling it
  only rescales Ki, Kd and the filter. `PID_BASE_ACTION` must be at or above
  `PID_IDLE_ACTION` (the build fails otherwise): below the floor both motors
  clamp to idle for small `u` and the controller has a dead zone. More
  authority comes from raising `PID_MAX_ACTION`, not from lowering the base.
  Starting point: the bench values of 2026-09-21 found with the positional
  form (small and large disturbances): `PID_KP 2.5f`, `PID_KI 2.5f`,
  `PID_KD 0.02f`, `PID_D_FC_HZ 50.0f`, `PID_LIM_D 300.0f`. The steady-state
  equation is the same, the transient differs (P and D act on differences),
  so they are to be confirmed on the bench.
- Terminal on the ST-LINK VCP (115200 8N1) logging to a file.
- Safety: propellers on, keep clear of the arm; B1 stops the motors.

## Steps

1. Build and flash (`build-and-flash-cubeide.md`). Reset the board with the
   ESCs **unpowered**. LD2 blinks for 1 s; both outputs hold action 0 (1 ms).
   The console prints "Pronta. Botao abre menu."
2. Press **B1**, the menu prints. Type `0` for the positional PID, `1` for
   the incremental one or `2` for the course structure (`3` runs the ESC
   calibration and comes back). The
   console echoes the form and prints "Ligue os ESCs, bips, botao continua."
3. Power the ESCs, wait for the arming beeps, press **B1**.
4. Encoder calibration: hold the arm at the **-45°** stop, press **B1**;
   at the **+45°** stop, press **B1**. The console prints
   `C,<c_neg>,<c_pos>,<dpc>,<stop>` and LD2 blinks fast. `dpc` is ±750
   (fixed scale); `stop` near 4530 (±45.3°) agrees with 2026-10-26. A stop
   more than 2° from 45° prints "Enc mediu +-<deg> graus. De novo." and
   asks for both points again.
5. Release the arm and press **B1** again. The console prints the run
   header once, `H,<tag>,<Kp>,<Ki>,<Kd>,<Ts>,<dpc>,<base>,<max>,<setpoint>`
   (gains × 1000, Ts in ms, dpc × 10000, actions in ‰, setpoint in tenths
   of a degree), then the controller starts with its state zeroed and the
   derivative filter primed on the current angle. Every tick (10 ms) one
   line prints, `<mode>,<tick>,<angle>,<error>,<P>,<I>,<D>,<u>`: mode `P`
   (positional), `V` (incremental) or `A` (course structure); tick since
   engagement, so a lost line shows as a gap; angle and error in tenths of a
   degree (error already in the loop sign, `PID_DIRECTION` applied); in the
   `P` form P, I and D are the three terms in action units and `u` is their
   saturated sum; in the `V` and `A` forms P, I and D are the three
   components of the increment `du` in hundredths of action and `u` is the
   accumulated, saturated output. Time = tick × 10 ms. LD2 toggles every tick.
6. **Sign check** (first run, and again after the ±45° calibration changed
   the angle convention): the arm must move *towards* the setpoint. If it
   moves away, press B1 (stops), flip `PID_DIRECTION`, rebuild, restart from
   step 1.
7. Tune P with the positional form and `PID_KI 0.0f`: raise `PID_KP` until
   the arm holds near the setpoint without sustained oscillation. Note the
   remaining steady-state error (error column, tenths of a degree).
8. Tune I. Positional: set `PID_KI` small (e.g. 0.5) and watch `i` ramp
   while the error persists and settle once the angle reaches the setpoint; if `i`
   pins at `±PID_LIM_INT`, the setpoint is not reachable or Ki is far too
   high. Incremental (same gains, menu option 1): watch `du`, which keeps the
   sign of the error while it persists (a few hundredths of action per tick
   at Ki 2.5 and 1°) and chatters around 0 at the setpoint, while `u` holds
   the action the arm needs. Raise `PID_KI` until the error is removed within
   a few seconds without slow oscillation. In either form, `u` pinned at
   `±PID_U_MAX` with the integral still pushing into the bound means the
   setpoint is not reachable with the available authority: lower it or raise
   `PID_MAX_ACTION`.
9. Tune D. The setpoint needs a rebuild, so the main test is a disturbance:
   tap the arm and watch the recovery.
   1. Regression: `PID_KD 0.0f` must log the same behaviour as the PI run,
      `d` reads 0.
   2. Noise floor: `PID_KD 0.2f`, `PID_D_FC_HZ 10.0f`, arm held still by
      hand. `d` chatters a few units around 0 (encoder boundary). If the
      motors buzz, lower `PID_D_FC_HZ` to 5 before touching Kd.
   3. Disturbance: release, tap the arm, log. Raise `PID_KD` until the
      overshoot after the tap shrinks and the return is faster; stop at the
      first buzz or oscillation that grows with Kd.
   4. Setpoint step: rebuild with `PID_SETPOINT_DEG 10.0f`, engage from 0°.
      `d` must not spike on the first tick; overshoot should be smaller than
      the PI record at the same Kp, Ki.
   5. With damping available, raise `PID_KP` and repeat the tap test.
10. Press **B1** to stop: both actions go to 0, the outputs are disabled and
    the console prints `stop,<dropped>`, the count of telemetry lines the DMA
    path dropped during the run (0 expected, see `uart-dma-telemetry.md`).
    Reset to run again (and to switch form).
11. Comparison run: same gains, same setpoint, one run per form, same tap on
    the arm. Compare overshoot and recovery time from the three logs; the `A`
    log shows the derivative kick at engagement if the arm starts off the
    setpoint.

## Expected result

A `C,...` line after the calibration, one `H,...` line at engagement, then a
`P,...`, `V,...` or `A,...` line every 10 ms with consecutive ticks; the angle column approaches the setpoint (in tenths of a degree) and
the error column approaches 0. With a small Ki the error closes slowly and `u` ramps towards the
holding action; with Ki active the error goes to zero and `u` settles at the action the
arm needs to hold the setpoint, with `du` around 0. With Kd active `d`
opposes the arm motion (negative while the angle rises) and returns to a few
units of chatter at rest. Angle in degrees = (counts − zero) × dpc / 10000,
with zero = (c_neg + c_pos) / 2 from the `C` line.

## Known failures

| Symptom | Cause | Fix |
|---|---|---|
| Motors never spin, ESC beeping | ESC powered before reset or not armed | Unpower, restart from step 1 |
| Arm runs away from the setpoint | Wrong loop sign | `PID_DIRECTION -1` |
| Arm oscillates and grows | Kp too high | Halve `PID_KP` |
| `u` pinned at ±`PID_U_MAX` | Setpoint unreachable or Kp huge | Lower setpoint or Kp; check the encoder counts move at all |
| Slow oscillation around the setpoint after adding Ki | Ki too high for this Kp | Halve `PID_KI` or raise `PID_KP` a little |
| `u` pinned at ±`PID_U_MAX` with `i` or `du` still pushing into it, error does not close | Not enough authority for the setpoint | Lower setpoint, raise `PID_MAX_ACTION` |
| `u` reads 0 for a long stretch while `i` or `du` grows | `PID_BASE_ACTION` below `PID_IDLE_ACTION`, both motors on the floor | Base at or above idle (the build now rejects it) |
| `C` line with `stop` moving more than ~0.3° from the last runs | Arm not pressed against a stop, or a stop moved | Redo the calibration against the stops; check the stops |
| `C` line with `dpc` = -750 | Encoder counts the other way: fine, the sign follows the stops | None; check `PID_DIRECTION` with the sign check |
| "Enc mediu +-<deg> graus. De novo." | Arm not at the stops, arm not moved between the two B1, encoder losing counts (#60) or dead | It asks again; if it repeats, run `APP_ENCODER_GT` (`encoder-ground-truth.md`) |
| Large overshoot after a saturated stretch, `u` stays at the bound after the error changed sign | Windup: the stored `u[k-1]` was not the saturated value | Bug: check `pidStep()` stores `u` after the `±PID_U_MAX` bound |
| `u` drifts with the arm at rest and no error | `PID_KI 0.0f` in the incremental form | Set `PID_KI` above 0 |
| Motors buzz at rest, `d` toggles ±(Kd·alpha·22.5) | Encoder quantization through D | Lower `PID_D_FC_HZ`, then `PID_KD` |
| Fast oscillation grows as Kd rises | Filter delay plus Kd exceeds the phase margin | Halve `PID_KD`; do not raise `PID_D_FC_HZ` to compensate |
| Slow return after a tap | Over-damped | Lower `PID_KD` or raise `PID_KP` |
| `d` pinned at ±`PID_LIM_D` | Count glitch or the arm was hit hard | Expected; it must return within ~3 tau |
| `d` spikes on the first tick after engagement | Reset did not sample the angle | Bug: check `pidReset()` gets `armAngleDeg()` |
| Counts do not change with the arm | Encoder wiring or TIM5 | Run `APP_ENCODER_GT` and move the arm by hand |
| Windup-like overshoot in the positional form but not in the incremental one at the same gains | Integrator clamp or freeze mis-set | Compare `i` at the bound with `PID_LIM_INT`; that difference is the point of the comparison run |

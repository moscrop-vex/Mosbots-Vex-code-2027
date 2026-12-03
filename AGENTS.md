# Operating rules for AI Agents

## Never loop
- Never retry a command or action with the identical error. After 2 identical
  failures, STOP: change approach or ask the user.
- If a failure happens BEFORE the command runs (e.g. `NotFound: FileSystem.access`,
  cwd / no-such-file / environment errors), treat it as an ENVIRONMENT problem,
  not a command problem. Diagnose the environment; do NOT re-run the same command.
- Use the `workdir` parameter instead of `cd`. Never depend on the session cwd.

## Be careful with destructive actions
- Never rename, move, or delete project directories or files without asking first.

## Work in small, verifiable steps
- Use a todo list for multi-step tasks.
- After editing, run the build/tests and read the actual output before claiming
  success.
- Do not dump huge tool output; summarize and truncate.

## This project (VEX V5 / C++)
- Build with `make`. The project directory name contains spaces, which the VEX
  makefile rejects. Build via a temporary copy or pass `P=` rather than renaming
  the directory.
- Source lives in `src/`, headers in `include/`.

### Robot layout (keep in sync with `src/main.cpp`)
- **Drive**: `DriveLeft1` P15, `DriveLeft2` P13, `DriveRight1` P14, `DriveRight2` P12 (18:1).
- **Lift**: `RightLift` P19, `LeftLift` P20 (18:1), hold brake. Keep lift locked (`brakeType::hold`) when not moving.
- **Intake**: `IntakeMotor` P17 (6:1). **Claw pitch**: `ClawUpDownMotor` P18 (36:1).
- **Spinny/toggle**: `spinnyassmotor` P11 (18:1) — toggle motor, do not spin it for scoring/release unless explicitly requested.
- **GPS**: `kaisCoolGps` P16, offsets `(-120, 0)` mm, heading 180° (facing back). `GpsYOffset` is TODO (distance from robot center to back edge, negative).
- **Controller**: `Axis3` fwd/back, `Axis1` turn. `ButtonRight` toggles slow mode. `ButtonLeft` hold = spinny forward. `R1/A` lift up, `R2/B/Y` lift down (per-side mapping in code). `L1/L2` intake fwd/rev. `Up/Down` claw pitch (debounced). Claw piston removed.
- **Auton**: starts by pitching claw up, then forward-then-back nudge to flip toggle while keeping legal start; ends by moving claw down to release pin. Tune waits on-robot.

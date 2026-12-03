/*----------------------------------------------------------------------------*/
/*                                                                            */
/*    Module:       main.cpp                                                  */
/*    Author:       errortoast                                                */
/*    Created:      10/2/2026, 2:26:42 PM                                     */
/*    Description:  V5 project - Mosbots 2027 Robot - Henry                   */
/*                                                                            */
/*----------------------------------------------------------------------------*/

#include <vex.h>

using namespace vex;

// vex system devices
brain Brain;
controller Controller1 = controller(primary);

// competition instance
competition Competition;

// Motor definitions (vex::PORTn is zero-indexed. for raw ints, use the port num-1)
// Drive
motor DriveLeft1(vex::PORT15, vex::ratio18_1, false);   // left back
motor DriveLeft2(vex::PORT13, vex::ratio18_1, false);   // left front
motor DriveRight1(vex::PORT14, vex::ratio18_1, true);   // right back
motor DriveRight2(vex::PORT12, vex::ratio18_1, true);  // right front

// Lift
motor RightLift(vex::PORT19, vex::ratio18_1, false);    // right lift
motor LeftLift(vex::PORT20, vex::ratio18_1, false);     // left lift

// Intake + claw up/down
motor IntakeMotor(vex::PORT17, vex::ratio6_1, false);       // intake (blue 600rpm)
motor ClawUpDownMotor(vex::PORT18, vex::ratio36_1, false);  // claw up/down (red 100rpm)

// Spinny motor (formerly claw piston)
constexpr int spinnySpeed = 75;

motor spinnyassmotor(vex::PORT11, vex::ratio18_1, false); // spinny ass motor to the toggle

// port, offset x, offset y, units, heading offset, turn direction
// Offsets are from robot center: +X = right, +Y = forward (mm).
// Sensor is facing back (180 deg) and 12 cm left of back edge center.
// X: 12 cm left = -120 mm. Y: set to distance from robot center to back edge (negative).
double GpsXOffset = -120.0;  // 12 cm left of centerline
double GpsYOffset = 0.0;     // TODO: set to -(distance from robot center to back edge, mm)
double gpsHeadingOffset = 180.0;  // facing back

gps kaisCoolGps(vex::PORT16, GpsXOffset, GpsYOffset, vex::distanceUnits::mm, gpsHeadingOffset, vex::turnType::right);

constexpr double kDriveDeadband = 8.0;
constexpr int kDriveMaxPct = 100;
constexpr int driveSpeed = 75;
constexpr int slowDriveSpeed = 45;
constexpr int liftSpeed = 60;
constexpr int intakeSpeed = 75;
constexpr int clawSpeed = 45;

inline double clampPct(double value) {
  if (value > kDriveMaxPct) {
    return kDriveMaxPct;
  }
  if (value < -kDriveMaxPct) {
    return -kDriveMaxPct;
  }
  return value;
}

inline double applyDeadband(int input) {
  if (input > -kDriveDeadband && input < kDriveDeadband) {
    return 0.0;
  }
  return static_cast<double>(input);
}

inline void driveTank(int forward, int turn, bool slowMode) {
  const double scale = slowMode
      ? slowDriveSpeed / 100.0
      : driveSpeed / 100.0;

  const double fwd = applyDeadband(forward);
  const double rot = applyDeadband(turn);

  const double leftSpeed = clampPct((fwd + rot) * scale);
  const double rightSpeed = clampPct((fwd - rot) * scale);

  DriveLeft1.spin(directionType::fwd, leftSpeed, velocityUnits::pct);
  DriveLeft2.spin(directionType::fwd, leftSpeed, velocityUnits::pct);
  DriveRight1.spin(directionType::fwd, rightSpeed, velocityUnits::pct);
  DriveRight2.spin(directionType::fwd, rightSpeed, velocityUnits::pct);
}

inline void setLiftMotor(motor &motorRef, bool up, bool down, int speed) {
  if (up) {
    motorRef.spin(directionType::fwd, speed, velocityUnits::pct);
  } else if (down) {
    motorRef.spin(directionType::rev, speed, velocityUnits::pct);
  } else {
    motorRef.stop(brakeType::hold);
  }
}

inline void setClawUpDownMotor(bool up, bool down, int speed = clawSpeed) {
  if (up) {
    ClawUpDownMotor.spin(directionType::fwd, speed, velocityUnits::pct);
  } else if (down) {
    ClawUpDownMotor.spin(directionType::rev, speed, velocityUnits::pct);
  } else {
    ClawUpDownMotor.stop(brakeType::hold);
  }
}

inline void clawUp(int speed = clawSpeed) {
  setClawUpDownMotor(true, false, speed);
}

inline void clawDown(int speed = clawSpeed) {
  setClawUpDownMotor(false, true, speed);
}

inline void stopClawUpDown() {
  setClawUpDownMotor(false, false);
}

inline void clawUpFor(int durationMs, int speed = clawSpeed) {
  clawUp(speed);
  wait(durationMs, msec);
  stopClawUpDown();
}

inline void clawDownFor(int durationMs, int speed = clawSpeed) {
  clawDown(speed);
  wait(durationMs, msec);
  stopClawUpDown();
}

inline void setSpinnyMotor(bool on, int speed = spinnySpeed, directionType dir = directionType::fwd) {
  if (on) {
    spinnyassmotor.spin(dir, speed, velocityUnits::pct);
  } else {
    spinnyassmotor.stop(brakeType::hold);
  }
}

void displayMotorTemperatures() {
  Controller1.Screen.clearScreen();
  Controller1.Screen.setCursor(1, 1);
  Controller1.Screen.print("DrL:%.0f DrR:%.0f",
                            (DriveLeft1.temperature(temperatureUnits::celsius)+DriveLeft2.temperature(temperatureUnits::celsius))/2,
                            (DriveRight1.temperature(temperatureUnits::celsius)+DriveRight2.temperature(temperatureUnits::celsius))/2);
  Controller1.Screen.setCursor(2, 1);
  Controller1.Screen.print("LLift:%.0f RLift:%.0f",
                            LeftLift.temperature(temperatureUnits::celsius),
                            RightLift.temperature(temperatureUnits::celsius));
  Controller1.Screen.setCursor(3, 1);
  Controller1.Screen.print("Claw:%.0f ClawUD:%.0f C",
                            IntakeMotor.temperature(temperatureUnits::celsius),
                            ClawUpDownMotor.temperature(temperatureUnits::celsius));
}

// (claw piston removed; spinnyassmotor is hold-controlled)

// Claw pitch debounce: ignore a brief opposite-direction signal at the start of a press
constexpr int kClawPitchDebounceSamples = 3;
int clawPitchUpSamples = 0;
int clawPitchDownSamples = 0;

// Drive state
bool slowModeEnabled = false;
bool slowModePressed = false;

/*---------------------------------------------------------------------------*/
/*                          Pre-Autonomous Functions                         */
/*---------------------------------------------------------------------------*/

void pre_auton(void) {
  DriveLeft1.setStopping(brakeType::brake);
  DriveRight1.setStopping(brakeType::brake);
  DriveLeft2.setStopping(brakeType::brake);
  DriveRight2.setStopping(brakeType::brake);
  
  LeftLift.setStopping(vex::brakeType::hold);
  RightLift.setStopping(vex::brakeType::hold);
  
  IntakeMotor.setStopping(brakeType::hold);
  ClawUpDownMotor.setStopping(brakeType::hold);

  spinnyassmotor.stop(brakeType::hold);
}

/*---------------------------------------------------------------------------*/
/*                              Autonomous Task                              */
/*---------------------------------------------------------------------------*/

void autonomous(void) {
  const int autoDriveSpeed = 70;

  // lock clamk (claw piston removed)
  
  setClawUpDownMotor(false, false, clawSpeed);

  // Pitch claw up at start, then nudge forward/back to flip toggle while keeping legal start.
  clawUpFor(300, clawSpeed);
  driveTank(autoDriveSpeed, 0, false);
  wait(250, msec);
  driveTank(-autoDriveSpeed, 0, false);
  wait(250, msec);
  driveTank(0, 0, false);

  setLiftMotor(LeftLift, true, false, liftSpeed);
  setLiftMotor(RightLift, true, false, liftSpeed);
  wait(500, msec);
  setLiftMotor(LeftLift, false, false, liftSpeed);
  setLiftMotor(RightLift, false, false, liftSpeed);

  driveTank(autoDriveSpeed, 0, false);
  wait(700, msec);
  driveTank(0, 0, false);

  driveTank(0, 100, false);
  wait(400, msec);
  driveTank(0, 0, false);

  driveTank(autoDriveSpeed, 0, false);
  wait(900, msec);
  driveTank(0, 0, false);

  // Score: move claw down to release pin.
  clawDownFor(300, clawSpeed);
  stopClawUpDown();
}

/*---------------------------------------------------------------------------*/
/*                              User Control Task                            */
/*---------------------------------------------------------------------------*/

void usercontrol(void) {
  while (true) {
    // Use the right stick for forward/back and the left stick for turning.
    int driveY = Controller1.Axis3.position();
    int turnX = Controller1.Axis1.position();

    if (Controller1.ButtonRight.pressing() && !slowModePressed) {
      slowModePressed = true;
      slowModeEnabled = !slowModeEnabled;
    } else if (!Controller1.ButtonRight.pressing()) {
      slowModePressed = false;
    }

    driveTank(driveY, turnX, slowModeEnabled);

    bool leftUp = Controller1.ButtonR1.pressing() || Controller1.ButtonA.pressing();
    bool leftDown = Controller1.ButtonR2.pressing();
    bool rightUp = Controller1.ButtonR1.pressing() || Controller1.ButtonB.pressing();
    bool rightDown = Controller1.ButtonR2.pressing() || Controller1.ButtonY.pressing();

    setLiftMotor(LeftLift, leftUp, leftDown, liftSpeed);
    setLiftMotor(RightLift, rightUp, rightDown, liftSpeed);

    if (Controller1.ButtonL1.pressing()) {
      IntakeMotor.spin(directionType::fwd, intakeSpeed, velocityUnits::pct);
    } else if (Controller1.ButtonL2.pressing()) {
      IntakeMotor.spin(directionType::rev, intakeSpeed, velocityUnits::pct);
    } else {
      IntakeMotor.stop(brakeType::hold);
    }

    // Debounce the pitch buttons so a brief bounce/crosstalk cannot flip direction
    clawPitchUpSamples = Controller1.ButtonUp.pressing() ? clawPitchUpSamples + 1 : 0;
    clawPitchDownSamples = Controller1.ButtonDown.pressing() ? clawPitchDownSamples + 1 : 0;

    bool pitchUp = clawPitchUpSamples >= kClawPitchDebounceSamples;
    bool pitchDown = clawPitchDownSamples >= kClawPitchDebounceSamples;

    setClawUpDownMotor(pitchUp, pitchDown);

    setSpinnyMotor(Controller1.ButtonLeft.pressing());

    wait(20, msec);
  }
}

int main() {
  Competition.autonomous(autonomous);
  Competition.drivercontrol(usercontrol);
  pre_auton();
  
  Brain.Screen.clearScreen();
  
  while (true) {
    displayMotorTemperatures();
    wait(1000, msec);
  }
}

#include "ClimberKinematics.h"

#include <math.h>

#include "LobotServoController.h"

namespace ClimberKinematics {
namespace {

const double kPi = 3.1415926535897932384626433832795;
const double kDefaultTolerance = 1.0e-6;
const double kServoMinimumAngle = -120.0 * kPi / 180.0;
const double kServoMaximumAngle = 120.0 * kPi / 180.0;
const double kServoPositionMaximum = 1000.0;

bool Finite_Number(double value) {
  return isfinite(value) != 0;
}

bool Valid_Parameters(const Parameters &p) {
  return Finite_Number(p.L1) && Finite_Number(p.L2) && Finite_Number(p.L3) &&
         Finite_Number(p.alpha2) && Finite_Number(p.alpha3) && p.L1 >= 0.0 &&
         p.L2 > 0.0 && p.L3 > 0.0;
}

bool Valid_Limits(const JointLimits &limits) {
  return Finite_Number(limits.minimum.theta1) &&
         Finite_Number(limits.minimum.theta2) &&
         Finite_Number(limits.minimum.theta3) &&
         Finite_Number(limits.maximum.theta1) &&
         Finite_Number(limits.maximum.theta2) &&
         Finite_Number(limits.maximum.theta3) &&
         limits.minimum.theta1 <= limits.maximum.theta1 &&
         limits.minimum.theta2 <= limits.maximum.theta2 &&
         limits.minimum.theta3 <= limits.maximum.theta3;
}

double Selected_Tolerance(double tolerance) {
  return Finite_Number(tolerance) && tolerance > 0.0 ? tolerance
                                                    : kDefaultTolerance;
}

bool Angle_Inside_Limits(double angle,
                         double minimum,
                         double maximum) {
  if (!Finite_Number(angle) || !Finite_Number(minimum) ||
      !Finite_Number(maximum) || minimum > maximum) {
    return false;
  }
  return angle >= minimum && angle <= maximum;
}

double Clamp_Unit(double value) {
  if (value > 1.0) {
    return 1.0;
  }
  if (value < -1.0) {
    return -1.0;
  }
  return value;
}

void Append_Elbow_Solutions(const Parameters &p,
                            double radialDistance,
                            double z,
                            double theta1,
                            double tolerance,
                            IKResult &result) {
  const double planarX = radialDistance - p.L1;
  const double denominator = 2.0 * p.L2 * p.L3;
  const double rawD =
      (planarX * planarX + z * z - p.L2 * p.L2 - p.L3 * p.L3) /
      denominator;

  if (!Finite_Number(rawD) || rawD > 1.0 + tolerance ||
      rawD < -1.0 - tolerance) {
    return;
  }

  const double d = Clamp_Unit(rawD);
  double sinMagnitudeSquared = 1.0 - d * d;
  if (sinMagnitudeSquared < 0.0) {
    sinMagnitudeSquared = 0.0;
  }
  const double sinMagnitude = sqrt(sinMagnitudeSquared);
  const uint8_t elbowCount = sinMagnitude <= tolerance ? 1 : 2;

  for (uint8_t elbow = 0; elbow < elbowCount; ++elbow) {
    if (result.solutionCount >= 2) {
      return;
    }

    const double s = elbow == 0 ? sinMagnitude : -sinMagnitude;
    JointAngles &solution = result.solutions[result.solutionCount];
    solution.theta1 = theta1;
    solution.theta3 = atan2(s, d) - p.alpha3;
    solution.theta2 =
        atan2(z, planarX) - atan2(p.L3 * s, p.L2 + p.L3 * d) -
        p.alpha2;
    ++result.solutionCount;
  }
}

void Filter_Solutions_By_Limits(const IKResult &raw,
                                const JointLimits &limits,
                                IKResult &filtered) {
  filtered = {};
  filtered.status = raw.status;
  filtered.theta1Singular = raw.theta1Singular;

  for (uint8_t i = 0; i < raw.solutionCount; ++i) {
    JointAngles candidate = raw.solutions[i];

    if (Joint_Angles_Within_Limits(candidate, limits)) {
      filtered.solutions[filtered.solutionCount++] = candidate;
    } else {
      ++filtered.rejectedByLimits;
    }
  }

  if (raw.status == IK_OK && filtered.solutionCount == 0) {
    filtered.status = IK_NO_SOLUTION_WITHIN_LIMITS;
  } else if (filtered.solutionCount > 0) {
    filtered.status = IK_OK;
  }
}

}  // namespace

bool Forward_Kinematics(const Parameters &p,
                        const JointAngles &joints,
                        CartesianPosition &position) {
  if (!Valid_Parameters(p) || !Finite_Number(joints.theta1) ||
      !Finite_Number(joints.theta2) || !Finite_Number(joints.theta3)) {
    return false;
  }

  const double q2 = joints.theta2 + p.alpha2;
  const double q23 = q2 + joints.theta3 + p.alpha3;
  const double radialDistance =
      p.L1 + p.L2 * cos(q2) + p.L3 * cos(q23);

  position.x = radialDistance * sin(joints.theta1);
  position.y = radialDistance * cos(joints.theta1);
  position.z = p.L2 * sin(q2) + p.L3 * sin(q23);
  return Finite_Number(position.x) && Finite_Number(position.y) &&
         Finite_Number(position.z);
}

IKResult Inverse_Kinematics(const Parameters &p,
                            const CartesianPosition &target,
                            double numericalTolerance) {
  IKResult result = {};
  result.status = IK_INVALID_INPUT;

  if (!Valid_Parameters(p)) {
    result.status = IK_INVALID_PARAMETERS;
    return result;
  }
  if (!Finite_Number(target.x) || !Finite_Number(target.y) ||
      !Finite_Number(target.z)) {
    return result;
  }

  const double tolerance = Selected_Tolerance(numericalTolerance);
  const double rho = hypot(target.x, target.y);
  const double lengthScale = 1.0 + p.L1 + p.L2 + p.L3;
  result.theta1Singular = rho <= tolerance * lengthScale;

  const double theta1 =
      result.theta1Singular ? 0.0 : atan2(target.x, target.y);
  Append_Elbow_Solutions(p, rho, target.z, theta1, tolerance, result);

  result.status = result.solutionCount > 0 ? IK_OK : IK_UNREACHABLE;
  return result;
}

uint8_t Joint_Limit_Violation_Mask(const JointAngles &joints,
                                   const JointLimits &limits) {
  if (!Valid_Limits(limits)) {
    return JOINT_1_OUT_OF_RANGE | JOINT_2_OUT_OF_RANGE |
           JOINT_3_OUT_OF_RANGE;
  }

  uint8_t violations = JOINT_LIMIT_OK;
  if (!Angle_Inside_Limits(joints.theta1,
                         limits.minimum.theta1,
                         limits.maximum.theta1)) {
    violations |= JOINT_1_OUT_OF_RANGE;
  }
  if (!Angle_Inside_Limits(joints.theta2,
                         limits.minimum.theta2,
                         limits.maximum.theta2)) {
    violations |= JOINT_2_OUT_OF_RANGE;
  }
  if (!Angle_Inside_Limits(joints.theta3,
                         limits.minimum.theta3,
                         limits.maximum.theta3)) {
    violations |= JOINT_3_OUT_OF_RANGE;
  }
  return violations;
}

bool Joint_Angles_Within_Limits(const JointAngles &joints,
                                const JointLimits &limits) {
  return Joint_Limit_Violation_Mask(joints, limits) == JOINT_LIMIT_OK;
}

IKResult Inverse_Kinematics_With_Limits(const Parameters &parameters,
                                        const CartesianPosition &target,
                                        const JointLimits &limits,
                                        double numericalTolerance) {
  IKResult result = {};
  if (!Valid_Limits(limits)) {
    result.status = IK_INVALID_PARAMETERS;
    return result;
  }

  const double tolerance = Selected_Tolerance(numericalTolerance);
  const IKResult normal =
      Inverse_Kinematics(parameters, target, tolerance);
  Filter_Solutions_By_Limits(normal, limits, result);
  return result;
}

bool Select_Preferred_Solution(const IKResult &result,
                               const JointAngles &currentJoints,
                               JointAngles &selectedSolution,
                               uint8_t *selectedIndex) {
  if (result.status != IK_OK || result.solutionCount == 0 ||
      !Finite_Number(currentJoints.theta1) ||
      !Finite_Number(currentJoints.theta2) ||
      !Finite_Number(currentJoints.theta3)) {
    return false;
  }

  // Preferred elbow rule / 肘部构型优先规则：
  // If exactly two solutions have different theta3 values, directly choose
  // a negative-theta3 solution. No equivalent-angle conversion is performed.
  // 当恰好有两组解且 theta3 不同时，直接选择 theta3 为负值的解；
  // 不进行任何等价角转换。
  if (result.solutionCount == 2U) {
    const double theta3Difference =
        fabs(result.solutions[0].theta3 - result.solutions[1].theta3);
    if (theta3Difference > kDefaultTolerance) {
      const bool firstIsNegative = result.solutions[0].theta3 < 0.0;
      const bool secondIsNegative = result.solutions[1].theta3 < 0.0;

      if (firstIsNegative || secondIsNegative) {
        // In the usual elbow pair only one value is negative. If both are
        // negative because of a fixed alpha3 offset, choose theta3 closest to
        // zero deterministically.
        // 通常只有一组 theta3 为负；若受 alpha3 偏置影响两组都为负，
        // 则确定性地选择 theta3 最接近零的一组。
        uint8_t negativeIndex = firstIsNegative ? 0U : 1U;
        if (firstIsNegative && secondIsNegative &&
            fabs(result.solutions[1].theta3) <
                fabs(result.solutions[0].theta3)) {
          negativeIndex = 1U;
        }

        selectedSolution = result.solutions[negativeIndex];
        if (selectedIndex != 0) {
          *selectedIndex = negativeIndex;
        }
        return true;
      }
    }
  }

  // Fallback for one solution, equal theta3 values, more than two solutions,
  // or no negative theta3: choose the nearest solution as before.
  // 单解、theta3 相同、多于两解或没有负 theta3 时，沿用最近解规则。
  uint8_t bestIndex = 0;
  double bestDistance = HUGE_VAL;
  for (uint8_t i = 0; i < result.solutionCount; ++i) {
    const double d1 = result.solutions[i].theta1 - currentJoints.theta1;
    const double d2 = result.solutions[i].theta2 - currentJoints.theta2;
    const double d3 = result.solutions[i].theta3 - currentJoints.theta3;
    const double distance = d1 * d1 + d2 * d2 + d3 * d3;
    if (distance < bestDistance) {
      bestDistance = distance;
      bestIndex = i;
    }
  }

  selectedSolution = result.solutions[bestIndex];
  if (selectedIndex != 0) {
    *selectedIndex = bestIndex;
  }
  return true;
}

bool Joint_Angle_To_Servo_Position(double angleRadians, uint16_t &position) {
  // Strict validation: do not clamp and do not convert equivalent angles.
  // 严格检查：不进行限幅，也不转换任何等价角。
  if (!Finite_Number(angleRadians) || angleRadians < kServoMinimumAngle ||
      angleRadians > kServoMaximumAngle) {
    return false;
  }

  // Linear mapping / 线性映射:
  // position = (angle - minimumAngle) / (maximumAngle - minimumAngle) * 1000
  const double mapped =
      (angleRadians - kServoMinimumAngle) /
      (kServoMaximumAngle - kServoMinimumAngle) * kServoPositionMaximum;
  const long rounded = lround(mapped);

  // This is a second defensive check before converting to uint16_t.
  // 转换为 uint16_t 前再次进行防御性检查。
  if (rounded < 0L || rounded > 1000L) {
    return false;
  }

  position = static_cast<uint16_t>(rounded);
  return true;
}

bool Joint_Angles_To_Servo_Positions(const JointAngles &joints,
                                     ServoPositions &positions) {
  // Use a temporary result so a failed angle cannot partially update output.
  // 使用临时结果，防止某个角度失败时只更新一部分输出。
  ServoPositions converted;
  if (!Joint_Angle_To_Servo_Position(joints.theta1, converted.theta1) ||
      !Joint_Angle_To_Servo_Position(joints.theta2, converted.theta2) ||
      !Joint_Angle_To_Servo_Position(joints.theta3, converted.theta3)) {
    return false;
  }

  positions = converted;
  return true;
}

bool Servo_Position_To_Joint_Angle(uint16_t position, double &angleRadians) {
  // uint16_t cannot be negative; only the upper boundary requires checking.
  // uint16_t 不可能小于 0，因此只需严格检查上边界。
  if (position > 1000U) {
    return false;
  }

  // Reverse linear mapping / 反向线性映射:
  // angle = minimumAngle + position/1000 * (maximumAngle-minimumAngle)
  angleRadians =
      kServoMinimumAngle +
      (static_cast<double>(position) / kServoPositionMaximum) *
          (kServoMaximumAngle - kServoMinimumAngle);
  return true;
}

bool Servo_Positions_To_Joint_Angles(const ServoPositions &positions,
                                     JointAngles &joints) {
  // Temporary output prevents a partial update on failure.
  // 使用临时输出，防止失败时只更新部分关节角。
  JointAngles converted;
  if (!Servo_Position_To_Joint_Angle(positions.theta1, converted.theta1) ||
      !Servo_Position_To_Joint_Angle(positions.theta2, converted.theta2) ||
      !Servo_Position_To_Joint_Angle(positions.theta3, converted.theta3)) {
    return false;
  }

  joints = converted;
  return true;
}

ArmController::ArmController(LobotServoController &servoController,
                             const Parameters &parameters,
                             const JointLimits &limits,
                             const ServoIds &servoIds)
    : servoController_(servoController),
      parameters_(parameters),
      limits_(limits),
      servoIds_(servoIds) {
  currentJoints_.theta1 = 0.0;
  currentJoints_.theta2 = 0.0;
  currentJoints_.theta3 = 0.0;
}

bool ArmController::Set_Current_Joint_Angles(const JointAngles &joints) {
  if (!Joint_Angles_Within_Limits(joints, limits_)) {
    return false;
  }
  currentJoints_ = joints;
  return true;
}

ControlStatus ArmController::Plan_Coordinate_Move(
    const CartesianPosition &target,
    CoordinateMovePlan &plan) const {
  CoordinateMovePlan candidate = {};
  const IKResult ik = Inverse_Kinematics_With_Limits(
      parameters_, target, limits_);

  if (ik.status == IK_UNREACHABLE) {
    return CONTROL_TARGET_UNREACHABLE;
  }
  if (ik.status == IK_NO_SOLUTION_WITHIN_LIMITS) {
    return CONTROL_NO_SOLUTION_WITHIN_LIMITS;
  }
  if (ik.status != IK_OK) {
    return CONTROL_INVALID_KINEMATICS;
  }

  if (!Select_Preferred_Solution(ik,
                             currentJoints_,
                             candidate.selectedJoints,
                             &candidate.selectedSolutionIndex)) {
    return CONTROL_SELECTION_FAILED;
  }

  if (!Joint_Angles_To_Servo_Positions(candidate.selectedJoints,
                                   candidate.servoPositions)) {
    return CONTROL_MAPPING_FAILED;
  }

  plan = candidate;
  return CONTROL_OK;
}

bool ArmController::Valid_Servo_Configuration(uint16_t moveTimeMs) const {
  if (moveTimeMs == 0U || servoIds_.theta1 > 31U ||
      servoIds_.theta2 > 31U || servoIds_.theta3 > 31U) {
    return false;
  }
  return servoIds_.theta1 != servoIds_.theta2 &&
         servoIds_.theta1 != servoIds_.theta3 &&
         servoIds_.theta2 != servoIds_.theta3;
}

ControlStatus ArmController::Move_To_Coordinate(
    const CartesianPosition &target,
    uint16_t moveTimeMs,
    CoordinateMovePlan *executedPlan) {
  if (!Valid_Servo_Configuration(moveTimeMs)) {
    return CONTROL_INVALID_SERVO_CONFIGURATION;
  }

  CoordinateMovePlan plan;
  const ControlStatus status = Plan_Coordinate_Move(target, plan);
  if (status != CONTROL_OK) {
    return status;
  }

  LobotServo commands[3];
  commands[0].ID = servoIds_.theta1;
  commands[0].Position = plan.servoPositions.theta1;
  commands[1].ID = servoIds_.theta2;
  commands[1].Position = plan.servoPositions.theta2;
  commands[2].ID = servoIds_.theta3;
  commands[2].Position = plan.servoPositions.theta3;

  servoController_.moveServos(commands, 3, moveTimeMs);
  currentJoints_ = plan.selectedJoints;
  if (executedPlan != 0) {
    *executedPlan = plan;
  }
  return CONTROL_OK;
}

ControlStatus ArmController::Servo_Positions_To_Coordinate(
    const ServoPositions &positions,
    JointAngles &joints,
    CartesianPosition &position) const {
  JointAngles convertedJoints;
  if (!Servo_Positions_To_Joint_Angles(positions, convertedJoints)) {
    return CONTROL_INVALID_SERVO_POSITION;
  }

  CartesianPosition convertedPosition;
  if (!Forward_Kinematics(parameters_, convertedJoints, convertedPosition)) {
    return CONTROL_INVALID_KINEMATICS;
  }

  joints = convertedJoints;
  position = convertedPosition;
  return CONTROL_OK;
}

double Degrees_To_Radians(double degrees) {
  return degrees * kPi / 180.0;
}

double Radians_To_Degrees(double radians) {
  return radians * 180.0 / kPi;
}

}  // namespace ClimberKinematics

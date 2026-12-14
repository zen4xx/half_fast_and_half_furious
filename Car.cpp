#include "Car.h"
#include <cmath>
#include <algorithm>

#define PI 3.1415

struct TorquePoint {
    double rpm;
    double torque;
};

float getEngineTorque(int rpm, float torque_multiplyer) {
    static const std::vector<TorquePoint> curve = {
        {800,  120}, {1000, 150}, {1500, 210}, {2000, 260},
        {2500, 290}, {3000, 310}, {3500, 320}, {4000, 320},
        {4500, 315}, {5000, 300}, {5500, 275}, {6000, 245},
        {6500, 210}, {7000, 160}
    };

    if (rpm <= curve.front().rpm) return curve.front().torque * torque_multiplyer;
    if (rpm >= curve.back().rpm) return curve.back().torque * torque_multiplyer;

    for (size_t i = 0; i < curve.size() - 1; i++) {
        const TorquePoint& p1 = curve[i];
        const TorquePoint& p2 = curve[i + 1];

        if (rpm >= p1.rpm && rpm <= p2.rpm) {
            float t = (rpm - p1.rpm) / (p2.rpm - p1.rpm);
            return p1.torque * torque_multiplyer + t * (p2.torque * torque_multiplyer - p1.torque * torque_multiplyer);
        }
    }
    return 0.0;
}

float getEngineRPM(float speed, float wheelRadius, float gearRatio, float finalDrive) {
    float wheelRPM = speed / (2.0 * PI * wheelRadius) * 60.0;
    return abs(wheelRPM * gearRatio * finalDrive);
}

void Car::accelerate(double dt) {
    if (this->RPM >= this->max_RPM || this->gear == 1) return;

    float engineTorque = getEngineTorque(this->RPM, this->torque_multiplyer);
    float wheelTorque = engineTorque * this->gears[this->gear] * this->final_drive * this->efficiency;
    float tractionForce = wheelTorque / this->wheel_radius;
    float gripForce = this->friction * this->weight * this->driven_weight * g;
    float wheelForce = std::min(tractionForce, gripForce);
    float totalForce = (gear > 1) ? wheelForce - this->rolling_resistance : wheelForce + this->rolling_resistance;
    
    this->speed += (totalForce / this->weight) * dt;
}

void Car::brake(double dt) {
    float gripForce = this->friction * this->weight * g;
    float brakeForce = std::min(this->max_brake_force, gripForce);
    float totalForce = brakeForce + this->air_resistance * this->speed * this->speed + ((this->speed >= 0) ? this->rolling_resistance : -this->rolling_resistance);
    float deceleration = totalForce / this->weight;

    if (this->speed > 0.0f) {
        this->speed -= deceleration * dt;
        if (this->speed < 0.0f) this->speed = 0.0f;
    } else if (this->speed < 0.0f) {
        this->speed += deceleration * dt;
        if (this->speed > 0.0f) this->speed = 0.0f;
    }
}

void Car::update(double dt) {
    this->RPM = getEngineRPM(this->speed, this->wheel_radius, this->gears[this->gear], this->final_drive);

    if (this->speed != 0) {
        if (gear > 1) this->speed -= (this->air_resistance * speed * speed) / this->weight * dt;
        else this->speed += (this->air_resistance * speed * speed) / this->weight * dt;

        float yaw_rate_rad = (this->speed / wheelbase) * tan(steer_angle);
        m_yaw += glm::degrees(yaw_rate_rad) * dt;

        m_front.x = sin(glm::radians(m_yaw));
        m_front.y = 0;
        m_front.z = cos(glm::radians(m_yaw));

        m_front = glm::normalize(m_front);
        m_right = glm::normalize(glm::cross(m_front, m_world_up));

        m_pos += m_front * float(this->speed * dt);

        m_mat = glm::rotate(glm::translate(m_original_rotation, m_pos), glm::radians(m_yaw), glm::vec3(0.f, 1.f, 0.f));

        m_engine->moveObject(m_scene_id, m_obj_id, m_mat);
    }
}

void Car::engine_brake(double dt) {
    if (this->speed <= 0 || this->gear == 1) return;
    float deceleration = (500 * torque_multiplyer * (RPM / max_RPM)) * gears[gear] * efficiency / (weight * wheel_radius); // 500 is engine deceleration torque
    speed -= deceleration * dt;
}

void Car::steer_right(double dt) {
    steer_angle += (float)(steer_speed * dt);
    if (steer_angle > max_steer_angle) steer_angle = max_steer_angle;
}

void Car::steer_left(double dt) {
    steer_angle -= (float)(steer_speed * dt);
    if (steer_angle < -max_steer_angle) steer_angle = -max_steer_angle;
}

void Car::reset_steer(double dt) {
    if (steer_angle > 0) {
        steer_angle -= (float)(steer_speed * dt);
        if (steer_angle < 0) steer_angle = 0;
    } else if (steer_angle < 0) {
        steer_angle += (float)(steer_speed * dt);
        if (steer_angle > 0) steer_angle = 0;
    }
}
#pragma once

#include "tiny_engine.h"
#include <cstddef>
#include <vector>
#include <string>

class Car 
{
public:
    inline void set(size_t scene_id, size_t obj_id, Tiny_engine *engine, glm::vec3 world_up, glm::mat4 rotation, glm::vec3 pos = glm::vec3(0)) 
    {
        m_scene_id = scene_id;
        m_obj_id = obj_id;
        m_engine = engine; 
        m_pos = pos;
        m_world_up = world_up;
        m_original_rotation = rotation;

        air_resistance = frontal_area * 1.225 * 0.5 * 0.3;
        rolling_resistance = 0.015 * weight * g;

        m_front.x = 0;
        m_front.y = 0;
        m_front.z = 1;

        m_front = glm::normalize(m_front);
        m_right = glm::normalize(glm::cross(m_front, m_world_up));

        m_pos += m_front;

        m_mat = glm::rotate(glm::translate(m_original_rotation, m_pos), glm::radians(m_yaw), glm::vec3(0.f, 1.f, 0.f));
        m_engine->moveObject(m_scene_id, m_obj_id, m_mat);
    }

    void steer_left(double dt);
    void steer_right(double dt);
    void reset_steer(double dt);

    void accelerate(double dt);
    void brake(double dt);
    void engine_brake(double dt);

    void update(double dt);

public:
    float torque_multiplyer = 1;
    int weight = 1000; // kg
    float max_RPM = 7000;
    
    float driven_weight = weight * 0.6;

    float friction = 2.f; 
    float wheel_radius = 0.254; // m 

    float g = 9.81; // m/s^2

    float frontal_area = 2.2;
    float efficiency = 0.90;

    float final_drive = 4.1;

    float max_brake_force = 15000.f; // N

    float air_resistance;
    float rolling_resistance;

    std::vector<float> gears = {
        -4,   // R
        255,  // N
        3.50, // 1
        2.10, // 2
        1.40, // 3
        1.00, // 4
        0.80  // 5
    };

    float speed = 0.f; // m/s
    float RPM = 1000;
    int gear = 2; // 1 is N (cause 0 is R)
    float steer_angle = 0.f;
    float max_steer_angle = glm::radians(35.f);
    float steer_speed = glm::radians(120.f);
    float wheelbase = 1.653215f; // wheel front origin - wheel rear origin

    float physical_max_steer = glm::radians(35.f);
    float max_lateral_g = 5.f;
    
public:
    Tiny_engine *m_engine = nullptr;
    size_t m_scene_id = 0;
    size_t m_obj_id = 0;
    
    glm::vec3 m_pos = glm::vec3(0);
    float m_yaw = 0.f;
    glm::vec3 m_front, m_right, m_world_up;

    glm::mat4 m_original_rotation;
    glm::mat4 m_mat;
};
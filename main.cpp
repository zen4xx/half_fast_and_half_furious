#include "renderer/renderer.h"
#include "tiny_engine.h"
#include "camera.h"
#include "Car.h"
#include <GLFW/glfw3.h>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <thread>
#include <iostream>
#include "sound.h"
#include "mp.h"
#include "Cars.h"
#include <cstdlib>
#include <ctime>


#define GAME_NAME "half fast & half furious"

Camera camera;

double lastX = 400, lastY = 300;
bool firstMouse = true;
 
void mouse_callback(GLFWwindow* window, double xpos, double ypos) {
     if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }
    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos;
 
    lastX = xpos;
    lastY = ypos;
  
    camera.ProcessMouseMovement(xoffset, yoffset);
}

int main() {
    uint8_t thread_count = std::thread::hardware_concurrency();
    auto engine = Tiny_engine(GAME_NAME, 1920, 1080, GAME_NAME, TINY_ENGINE_MAX_MSAA_QUALITY, thread_count, true);

    glfwSetCursorPosCallback(engine.getWindow(), mouse_callback);
    glfwSetInputMode(engine.getWindow(), GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    if (glfwRawMouseMotionSupported())
        glfwSetInputMode(engine.getWindow(), GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);

    srand(time(0));

    // totaly better than viewer
    std::vector<std::string> skyboxes =
    {
        "golden_bay_2k.hdr",
        "brick_factory_01_2k.hdr",
        "spruit_sunrise_2k.hdr",
        "the_sky_is_on_fire_2k.hdr"
    };

    size_t main = engine.createScene(skyboxes[rand() % skyboxes.size()]);
    engine.setDirLight(main, -glm::normalize(engine.getSceneEnv(main).toSun));
    engine.setDirLightColor(main, glm::normalize(engine.getSceneEnv(main).color));    
    engine.setAmbient(main, glm::vec3(0.f, 0.f, 0.f));
    engine.setDrawDistance(main, 100.f);
    engine.setView(main, camera.GetViewMatrix());

    tiny_engine::Object plane;
    plane.scene_id = main;
    plane.albedo_path = "asphalt/checkered_pavement_tiles_diff_2k.jpg";
    plane.mr_path = "asphalt/checkered_pavement_tiles_arm_2k.jpg";
    plane.normal_path = "asphalt/checkered_pavement_tiles_nor_gl_2k.jpg";
    plane.gltf_model_path = "asphalt/plane.gltf";
    plane.pos = glm::rotate(glm::mat4(1), glm::radians(-180.f), glm::vec3(0.f, 0.f, 1.f));

    engine.addObject(plane);

    tiny_engine::Object lrwheel, lfwheel, rrwheel, rfwheel;
    lrwheel.scene_id = main;
    lrwheel.gltf_model_path = "wheel/wheel.gltf"; // R = 0.2255
    lrwheel.albedo_path = "wheel/Material.003_baseColor.png";
    lrwheel.normal_path = "wheel/Material.003_normal.png";
    lrwheel.mr_path = "wheel/Material.003_occlusionRoughnessMetallic.png";
    lrwheel.pos = glm::translate(glm::mat4(1), glm::vec3(-0.581201, -0.281745, -0.583227));
    rrwheel = rfwheel = lfwheel = lrwheel;

    Mp mp;
    bool is_mp;
    std::cout << "is multiplayer 1/0: ";
    std::cin >> is_mp;

    int car_index;
    std::cout << "choose car from 0 to 4: ";
    std::cin >> car_index;

    Car car;
    
    set_car(car_index, car);

    if (is_mp == 0) {
        tiny_engine::Object car_obj = create_car_obj(car_index, main);
        size_t mustang_id = engine.addObject(car_obj);
        car.set(main, mustang_id, &engine, glm::vec3(0.0f, 1.0f, 0.0f), glm::rotate(glm::mat4(1.f), glm::radians(180.f), glm::vec3(1.0f, 0.0f, 0.0f)));
        
        engine.addObject(lrwheel);
        engine.addObject(lfwheel);
        engine.addObject(rrwheel);
        engine.addObject(rfwheel);
    }
    else {
        std::string ip, name;
        int gamemode;
        std::cout << "enter server ip: ";
        std::cin >> ip;
        std::cout << "enter your name: ";
        std::cin >> name;
        std::cout << "enter the gamemode (0 is without any gamemodes, 1 is catch the helmet): ";
        std::cin >> gamemode;
        
        mp.set_player(name.c_str(), car_index, ip, &engine, main, char(gamemode));
    
        std::cout << "write something to start\n";
        std::cin >> ip;
        mp.start();
        
        car.set(main, mp.get_local_player_obj_id(), &engine, glm::vec3(0.0f, 1.0f, 0.0f), glm::rotate(glm::mat4(1.f), glm::radians(180.f), glm::vec3(1.0f, 0.0f, 0.0f)));
    }

    car.m_pos.y -= 0.07f;

    bool key_1 = 0, key_2 = 0, free_cam = 0, third_person_cam = 0;
    bool is_free_cam = 0;
    glm::vec3 car_tail_pos = glm::vec3(0);
    glm::vec3 lrwheel_origin = glm::vec3(-0.581201, 0.293452, -0.412025); 
    glm::vec3 lfwheel_origin = glm::vec3(-0.581201, 0.293452, 1.24119);
    glm::vec3 rrwheel_origin = glm::vec3(0.581201, 0.293452, -0.412025);
    glm::vec3 rfwheel_origin = glm::vec3(0.581201, 0.293452, 1.24119);
    float wheel_angle = 0.f;

    constexpr float wheel_radius = 0.2255f;

    Sound_engine sound_engine;
    sound_engine.start();

    while (engine.isWindowOpen()){
        if (engine.isKeyPressed(GLFW_KEY_W)) camera.ProcessKeyboard(GLFW_KEY_W, engine.getDeltaTime());
        if (engine.isKeyPressed(GLFW_KEY_S)) camera.ProcessKeyboard(GLFW_KEY_S, engine.getDeltaTime());
        if (engine.isKeyPressed(GLFW_KEY_D)) camera.ProcessKeyboard(GLFW_KEY_D, engine.getDeltaTime());
        if (engine.isKeyPressed(GLFW_KEY_A)) camera.ProcessKeyboard(GLFW_KEY_A, engine.getDeltaTime());

        if (engine.isKeyPressed(GLFW_KEY_F)) std::cout << engine.getFPSCount() << std::endl;

        if (engine.isKeyPressed(GLFW_KEY_UP)) { car.accelerate(engine.getDeltaTime()); sound_engine.setThrottle(1.f); }
        else { car.engine_brake(engine.getDeltaTime()); sound_engine.setThrottle(0.f); }
        
        if (engine.isKeyPressed(GLFW_KEY_DOWN)) car.brake(engine.getDeltaTime());

        float v2 = car.speed * car.speed;
        float dynamic_max_steer = car.physical_max_steer;
        
        if (v2 > 0.1f) {
            float max_tan_delta = (car.max_lateral_g * car.g * car.wheelbase) / v2;
            dynamic_max_steer = std::atan(max_tan_delta);
        }
        
        car.max_steer_angle = glm::min(car.physical_max_steer, dynamic_max_steer);
        
        float steer_speed_factor = glm::clamp(1.0f - (std::abs(car.speed) / 50.0f), 0.2f, 1.0f);
        car.steer_speed = glm::radians(120.f) * steer_speed_factor;

        bool is_steering = false;
        if (engine.isKeyPressed(GLFW_KEY_RIGHT)) { 
            car.steer_right(engine.getDeltaTime()); 
            is_steering = true; 
        }
        if (engine.isKeyPressed(GLFW_KEY_LEFT)) { 
            car.steer_left(engine.getDeltaTime()); 
            is_steering = true; 
        }
        if (!is_steering) {
            car.reset_steer(engine.getDeltaTime());
        }

        if (engine.isKeyPressed(GLFW_KEY_1)) key_1 = 1;
        else if (!engine.isKeyPressed(GLFW_KEY_1) && key_1 == 1) { key_1 = 0; car.gear--; }
        
        if (engine.isKeyPressed(GLFW_KEY_2)) key_2 = 1;
        else if (!engine.isKeyPressed(GLFW_KEY_2) && key_2 == 1) { key_2 = 0; car.gear++; }
        
        if (engine.isKeyPressed(GLFW_KEY_C)) free_cam = 1;
        else if (!engine.isKeyPressed(GLFW_KEY_C) && free_cam == 1) {
            free_cam = 0; is_free_cam = 1; 
            camera.Position = glm::vec3(car_tail_pos.x, car_tail_pos.y - 1.5f, -car_tail_pos.z); 
            camera.Yaw = car.m_yaw - 90.f; 
            camera.updateCameraVectors(); 
        }
        
        if (engine.isKeyPressed(GLFW_KEY_X)) third_person_cam = 1;
        else if (!engine.isKeyPressed(GLFW_KEY_X) && third_person_cam == 1) { third_person_cam = 0; is_free_cam = 0; }

        std::cout << "RPM: " << car.RPM << std::endl;
        std::cout << "speed km/h: " << car.speed * 3.6 << std::endl;
        std::cout << "gear: " << car.gear - 1 << std::endl;
        
        car.update(engine.getDeltaTime());

        if (is_free_cam)
            engine.setView(main, camera.GetViewMatrix());
        else {
            if (car.gear != 0)
                car_tail_pos = car.m_pos - (car.m_front * 3.f * ((car.speed/50)+1.f));
            else 
                car_tail_pos = car.m_pos - (car.m_front * -5.f * ((-car.speed/50)+1.f)); // reverse

            engine.setView(main, glm::lookAt(glm::vec3(car_tail_pos.x, car_tail_pos.y - 1.5f, -car_tail_pos.z), glm::vec3(car.m_pos.x, car.m_pos.y - 1.f, -car.m_pos.z), camera.WorldUp));
        }
             
        wheel_angle += (car.speed / wheel_radius) * engine.getDeltaTime();
        glm::mat4 lrwm, lfwm, rrwm, rfwm;
        //left rear
        lrwm = glm::translate(car.m_mat, lrwheel_origin);
        lrwm = glm::rotate(lrwm, wheel_angle, glm::vec3(1.0f, 0.0f, 0.0f));

        //right rear
        rrwm = glm::translate(car.m_mat, rrwheel_origin);
        rrwm = glm::rotate(rrwm, wheel_angle, glm::vec3(1.0f, 0.0f, 0.0f));
        rrwm = glm::rotate(rrwm, glm::radians(180.f), glm::vec3(0.0f, 1.0f, 0.0f));

        //left front
        lfwm = glm::translate(car.m_mat, lfwheel_origin);
        lfwm = glm::rotate(lfwm, car.steer_angle, glm::vec3(0.0f, 1.0f, 0.0f));
        lfwm = glm::rotate(lfwm, wheel_angle, glm::vec3(1.0f, 0.0f, 0.0f));

        //right front
        rfwm = glm::translate(car.m_mat, rfwheel_origin);
        rfwm = glm::rotate(rfwm, car.steer_angle, glm::vec3(0.0f, 1.0f, 0.0f));
        rfwm = glm::rotate(rfwm, wheel_angle, glm::vec3(1.0f, 0.0f, 0.0f));
        rfwm = glm::rotate(rfwm, glm::radians(180.f), glm::vec3(0.0f, 1.0f, 0.0f));

        if (is_mp)
            mp.update(glm::rotate(glm::translate(glm::rotate(glm::mat4(1.f), glm::radians(180.f), glm::vec3(1.0f, 0.0f, 0.0f)), car.m_pos), glm::radians(car.m_yaw), glm::vec3(0.f, 1.f, 0.f)), lrwm, lfwm, rrwm, rfwm);
        else
        {
            engine.moveObject(lrwheel, lrwm);
            engine.moveObject(lfwheel, lfwm);
            engine.moveObject(rrwheel, rrwm);
            engine.moveObject(rfwheel, rfwm);
        }
        
        sound_engine.setRPM(car.RPM);
        engine.update();
        engine.drawScene(main);
    }
    return 0;
}

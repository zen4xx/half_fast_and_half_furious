#include "renderer/renderer.h"
#include "tiny_engine.h"
#include "camera.h"
#include "Car.h"
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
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
    plane.albedo_path = "plane/TwoSidedPlane_BaseColor.png";
    plane.mr_path = "plane/TwoSidedPlane_MetallicRoughness.png";
    plane.normal_path = "plane/TwoSidedPlane_Normal.png";
    plane.gltf_model_path = "plane/TwoSidedPlane.gltf";
    plane.pos = glm::scale(glm::rotate(glm::mat4(1), glm::radians(-180.f), glm::vec3(0.f, 0.f, 1.f)), glm::vec3(50.f));

    engine.addObject(plane);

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
        std::cout << car_obj.albedo_path << std::endl;
        size_t mustang_id = engine.addObject(car_obj);
        car.set(main, mustang_id, &engine, glm::vec3(0.0f, 1.0f, 0.0f), glm::rotate(glm::mat4(1.f), glm::radians(180.f), glm::vec3(1.0f, 0.0f, 0.0f)));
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

    bool key_1 = 0, key_2 = 0, free_cam = 0, third_person_cam = 0;
    bool is_free_cam = 0;
    glm::vec3 car_tail_pos = glm::vec3(0);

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
        if (engine.isKeyPressed(GLFW_KEY_RIGHT)) car.turn(right, engine.getDeltaTime());
        if (engine.isKeyPressed(GLFW_KEY_LEFT)) car.turn(left, engine.getDeltaTime());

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
        
        if (is_mp)
            mp.update(glm::rotate(glm::translate(glm::rotate(glm::mat4(1.f), glm::radians(180.f), glm::vec3(1.0f, 0.0f, 0.0f)), car.m_pos), glm::radians(car.m_yaw), glm::vec3(0.f, 1.f, 0.f)));
        
        sound_engine.setRPM(car.RPM);
        engine.update();
        engine.drawScene(main);
    }
    return 0;
}
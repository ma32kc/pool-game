#include "BilliardsGame.hpp"

#include <GLFW/glfw3.h>

#include <cstdlib>
#include <exception>
#include <iostream>

namespace {
void keyCallback(GLFWwindow* window, int key, int, int action, int) {
    auto* game = static_cast<BilliardsGame*>(glfwGetWindowUserPointer(window));
    if (game) {
        game->onKey(key, action);
    }
}
}

int main() {
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW\n";
        return EXIT_FAILURE;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_DOUBLEBUFFER, GLFW_TRUE);

    GLFWwindow* window = glfwCreateWindow(1400, 900, "PhysX Billiards", nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window\n";
        glfwTerminate();
        return EXIT_FAILURE;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    try {
        BilliardsGame game(window);
        glfwSetWindowUserPointer(window, &game);
        glfwSetKeyCallback(window, keyCallback);

        double lastTime = glfwGetTime();
        while (!glfwWindowShouldClose(window)) {
            const double now = glfwGetTime();
            const float deltaTime = static_cast<float>(now - lastTime);
            lastTime = now;

            glfwPollEvents();
            game.update(deltaTime);
            game.render();
            glfwSwapBuffers(window);
        }
    } catch (const std::exception& ex) {
        std::cerr << ex.what() << '\n';
        glfwDestroyWindow(window);
        glfwTerminate();
        return EXIT_FAILURE;
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return EXIT_SUCCESS;
}

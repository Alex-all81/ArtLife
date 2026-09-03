#pragma once
#include "Simulation.h"
#include <mutex>
#include <queue>
#include <functional>
#include <string>

class ConfigWindow {
public:
    ConfigWindow();
    ~ConfigWindow();

    // Главный метод отрисовки окна настроек
    void render(
        Simulation& sim,
        std::queue<std::function<void()>>& actionQueue,
        std::mutex& actionMutex,
        bool& show_window
    );

private:
    bool initialized = false;
    WorldConfig ui_config;

    char custom_save_path[128] = "config_custom.json";
    char custom_load_path[128] = "config.json";

    // Хелпер для отрисовки элемента управления с всплывающим подробным описанием
    void drawConfigItem(const std::string& label, float& value, float min_val, float max_v, const std::string& desc, bool is_float = true);
    void drawConfigItem(const std::string& label, int& value, int min_val, int max_v, const std::string& desc);
    void drawConfigItem(const std::string& label, bool& value, const std::string& desc);
};

#pragma once
#include "Simulation.h"
#include "HistoryStack.h"
#include "imgui.h"
#include <mutex>
#include <queue>
#include <functional>
#include <string>
#include <limits>

// Поля сравнения для структуры WorldConfig (безопасное посимвольное и строковое сравнение)
inline bool operator==(const WorldConfig& a, const WorldConfig& b) {
    return a.grid_width == b.grid_width &&
           a.grid_height == b.grid_height &&
           a.initial_animals == b.initial_animals &&
           a.initial_plants == b.initial_plants &&
           a.sunlight_base == b.sunlight_base &&
           a.min_sunlight == b.min_sunlight &&
           a.max_sunlight == b.max_sunlight &&
           a.seasons_enabled == b.seasons_enabled &&
           a.seasons_period == b.seasons_period &&
           a.fertility_decay == b.fertility_decay &&
           a.mutation_step == b.mutation_step &&
           a.replace_factor == b.replace_factor &&
           a.initial_herbivore_ratio == b.initial_herbivore_ratio &&
           a.base_max_age == b.base_max_age &&
           a.maturation_mult == b.maturation_mult &&
           a.maturation_add == b.maturation_add &&
           a.lifespan_mult == b.lifespan_mult &&
           a.coop_mult == b.coop_mult &&
           a.altruism_threshold == b.altruism_threshold &&
           a.altruism_parent_threshold == b.altruism_parent_threshold &&
           a.altruism_parent_reserve == b.altruism_parent_reserve &&
           a.altruism_transfer_mult == b.altruism_transfer_mult &&
           a.altruism_target_threshold == b.altruism_target_threshold &&
           a.child_eff_boost == b.child_eff_boost &&
           a.drag_mult == b.drag_mult &&
           a.record_interval == b.record_interval &&
           a.records_dir == b.records_dir &&
           a.saves_dir == b.saves_dir;
}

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
    // Было ли окно видимо в прошлом кадре - используется, чтобы подтягивать
    // актуальный sim.config при КАЖДОМ (пере)открытии панели, а не один раз
    // за всё время жизни приложения (иначе после Restart/Load Snapshot панель
    // показывала бы старые значения).
    bool was_visible = false;
    WorldConfig ui_config;
    WorldConfig backup_state; // Резервная копия состояния перед началом редактирования / для Cancel
    ImGuiID last_active_id = 0; // Идентификатор активного виджета ImGui на прошлом кадре

    char custom_save_path[128] = "config_custom.json";
    char custom_load_path[128] = "config.json";

    // Стек истории Undo/Redo для конфигурации
    HistoryStack<WorldConfig> history;

    // Хелперы для отрисовки элементов управления с подробным описанием.
    // min_val/max_v - удобный диапазон ПЕРЕТАСКИВАНИЯ слайдера (слайдер физически не
    // может уйти дальше своих же границ, это просто эргономика мыши). hard_min/hard_max -
    // реальный предел значения, которым клэмпится ТОЛЬКО текстовое поле ввода; по
    // умолчанию не ограничено вообще (кроме диапазона самого типа), кроме полей, где есть
    // настоящее математическое/физическое обоснование для потолка/пола (передаются явно
    // в местах вызова с комментарием почему).
    void drawConfigItem(const std::string& label, float& value, float min_val, float max_v, const std::string& desc,
        float hard_min = -std::numeric_limits<float>::max(), float hard_max = std::numeric_limits<float>::max());
    void drawConfigItem(const std::string& label, int& value, int min_val, int max_v, const std::string& desc,
        int hard_min = std::numeric_limits<int>::min(), int hard_max = std::numeric_limits<int>::max());
    void drawConfigItem(const std::string& label, bool& value, const std::string& desc);

    // Записывает ui_config в файл конфигурации ТЕКУЩЕГО экземпляра симуляции
    // (Simulation::getConfigPath(), не config.json) и применяет его к живой
    // симуляции. При alsoRestart=true - выполняет полноценный restart() из этого
    // файла, иначе поля секции "Restart Required" не подхватятся.
    void applyConfig(Simulation& sim, std::queue<std::function<void()>>& actionQueue, std::mutex& actionMutex, bool alsoRestart);
};

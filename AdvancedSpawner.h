#pragma once
#include "Simulation.h"
#include "GeneRadarChart.h"
#include <mutex>
#include <queue>
#include <functional>
#include <vector>
#include <string>

class AdvancedSpawner {
public:
    AdvancedSpawner();
    ~AdvancedSpawner();

    // Главный публичный метод отрисовки и управления, вызываемый из основного цикла GUI
    void render(
        Simulation& sim,
        std::queue<std::function<void()>>& actionQueue,
        std::mutex& actionMutex,
        unsigned int gridTexture,
        const std::vector<Cell>& guiGrid,
        int selected_x,
        int selected_y,
        bool has_selected_cell,
        bool& show_window
    );

private:
    // --- Координаты и Кисти (Brush Settings) ---
    int target_x = 0;
    int target_y = 0;
    int brush_mode = 0; // 0 = Single Cell, 1 = Circle Area, 2 = Rectangle Area, 3 = Global World
    float radius = 5.0f;
    float rect_width = 10.0f;
    float rect_height = 10.0f;
    float rotation = 0.0f; // В радианах

    int spawn_quantity = 50;
    int distribution_mode = 0; // 0 = Uniform Scatter, 1 = Dense Cluster (Gaussian)
    bool overwrite_existing = false;

    // --- Кастомизация генов Животных (Animal Genetics) ---
    Genes animal_base_genes;
    bool animal_enable_variance = false;
    float animal_variance_spread = 0.15f;
    int animal_distribution_type = 0; // 0 = Uniform, 1 = Gaussian

    // --- Кастомизация генов Растений (Plant Genetics) ---
    Genes plant_base_genes;
    bool plant_enable_variance = false;
    float plant_variance_spread = 0.15f;
    int plant_distribution_type = 0; // 0 = Uniform, 1 = Gaussian
    int plant_density_per_cell = 10;
    int plant_density_variance = 3;

    // --- Пользовательские Пресеты (Presets Logic) ---
    std::vector<std::string> preset_names;
    int current_preset_idx = 0;
    char save_preset_name_buf[64] = "";
    
    void loadPresets();
    void savePreset(const std::string& name, bool is_animal);
    void applyPreset(const std::string& name);

    // --- Виджет Лепестковой диаграммы для превью ---
    GeneRadarChart preview_chart;
    void updateRadarPreview(const Simulation& sim, bool is_animal);

    // --- Помощники математических расчетов ---
    std::vector<int> collectBrushCells(int width, int height) const;
    void generateSpawns(
        Simulation& sim,
        std::queue<std::function<void()>>& actionQueue,
        std::mutex& actionMutex,
        bool is_animal
    );
};

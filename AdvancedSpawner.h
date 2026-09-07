#pragma once
#include "Simulation.h"
#include "GeneRadarChart.h"
#include "HistoryStack.h"
#include "imgui.h"
#include <atomic>
#include <mutex>
#include <queue>
#include <functional>
#include <vector>
#include <string>
#include <cstring>

// Структура снимка состояния интерактивного спавнера для истории Undo/Redo
struct SpawnerState {
    Genes animal_genes;
    bool animal_variance = false;
    float animal_spread = 0.15f;
    int animal_dist = 0;
    
    Genes plant_genes;
    bool plant_variance = false;
    float plant_spread = 0.15f;
    int plant_dist = 0;
    int plant_density = 10;
    int plant_variance_density = 3;
    
    int target_x = 0;
    int target_y = 0;
    int brush_mode = 0;
    float radius = 5.0f;
    float rect_w = 10.0f;
    float rect_h = 10.0f;
    float rotation = 0.0f;
    int spawn_qty = 50;
    int dist_mode = 0;
    bool overwrite = false;

    bool operator==(const SpawnerState& o) const {
        return animal_variance == o.animal_variance &&
               animal_spread == o.animal_spread &&
               animal_dist == o.animal_dist &&
               plant_variance == o.plant_variance &&
               plant_spread == o.plant_spread &&
               plant_dist == o.plant_dist &&
               plant_density == o.plant_density &&
               plant_variance_density == o.plant_variance_density &&
               target_x == o.target_x &&
               target_y == o.target_y &&
               brush_mode == o.brush_mode &&
               radius == o.radius &&
               rect_w == o.rect_w &&
               rect_h == o.rect_h &&
               rotation == o.rotation &&
               spawn_qty == o.spawn_qty &&
               dist_mode == o.dist_mode &&
               overwrite == o.overwrite &&
               std::memcmp(&animal_genes, &o.animal_genes, sizeof(Genes)) == 0 &&
               std::memcmp(&plant_genes, &o.plant_genes, sizeof(Genes)) == 0;
    }
};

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
        int guiGridWidth,
        int guiGridHeight,
        int selected_x,
        int selected_y,
        bool has_selected_cell,
        bool& show_window
    );

private:
    // --- Координаты и Кисти (Brush Settings) ---
    int target_x = 0;
    int target_y = 0;
    int brush_mode = 1; // 0 = Single Cell, 1 = Circle Area, 2 = Rectangle Area, 3 = Global World
    float radius = 5.0f; // Переустанавливается на 20% ширины карты при первом рендере (нужен sim.getWidth())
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
    // Раздельные списки/индексы для животных и растений: пресеты хранятся в одном
    // presets.json, но должны фильтроваться по типу, иначе вкладка одного типа
    // может незаметно применить пресет другого типа к скрытому набору генов.
    std::vector<std::string> preset_names_animal;
    std::vector<std::string> preset_names_plant;
    int current_preset_idx_animal = 0;
    int current_preset_idx_plant = 0;
    char save_preset_name_buf[64] = "";
    
    void loadPresets();
    void savePreset(const std::string& name, bool is_animal);
    void applyPreset(const std::string& name);
    void deletePreset(const std::string& name, bool is_animal);

    // Строка слайдер+числовое поле для одного гена (общая для вкладок Animal и Plant)
    void drawGeneSlider(const std::string& name, GeneId id, Genes& genes);
    // Текст результата последнего спавна для нужной вкладки
    std::string spawnStatusText(bool is_animal) const;
    // Рисует его поверх только что отрисованной кнопки SPAWN (второй строкой снизу),
    // а не отдельным виджетом под ней, который обрезался из-за нехватки места
    void drawSpawnStatusOverlay(bool is_animal);

    // --- Стек истории Undo/Redo для спавнера ---
    bool initialized = false;
    HistoryStack<SpawnerState> history;
    SpawnerState backup_state; // Резервная копия состояния перед редактированием
    ImGuiID last_active_id = 0; // Идентификатор активного виджета ImGui на прошлом кадре

    // Клик-перетаскивание прицела по мини-карте не идёт через обычный виджет ImGui,
    // поэтому границы жеста (начало/конец) для Undo/Redo отслеживаются вручную.
    bool map_target_dragging = false;
    SpawnerState map_target_drag_backup;

    SpawnerState getSpawnerState() const;
    void setSpawnerState(const SpawnerState& s);

    // --- Виджет Лепестковой диаграммы для превью ---
    GeneRadarChart preview_chart;
    void updateRadarPreview(const Simulation& sim, bool is_animal);

    // --- Обратная связь о результате последнего спавна (заполняется из очереди actionQueue,
    // читается из GUI-потока в render(), поэтому храним атомарно) ---
    static constexpr int SPAWN_RESULT_IDLE = -2;
    static constexpr int SPAWN_RESULT_PENDING = -1;
    std::atomic<int> last_spawn_result{SPAWN_RESULT_IDLE};
    int last_spawn_requested = 0;
    bool last_spawn_was_animal = true;

    // --- Помощники математических расчетов ---
    std::vector<int> collectBrushCells(int width, int height) const;
    void generateSpawns(
        Simulation& sim,
        std::queue<std::function<void()>>& actionQueue,
        std::mutex& actionMutex,
        bool is_animal
    );
};

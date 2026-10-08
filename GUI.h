#pragma once
#include "Simulation.h"
#include "GeneRadarChart.h"
#include <SDL.h>
#include <vector>
#include <cstdint>
#include <string>
#include <map>
#include <thread>
#include <mutex>
#include <memory>

class AdvancedSpawner;
class ConfigWindow;
#include <atomic>
#include <unordered_set>
#include <queue>
#include <functional>
#include <chrono>

struct ImDrawList;
struct ImVec2;

struct ViewModeHandler {
    std::string name;
    bool hasGradient = false;
    std::string textLegend;
    std::string gradientMinLabel;
    std::string gradientMaxLabel;
    float physicalRange = 1.0f;

    std::function<float(const Cell&, const Simulation&)> getHeatmapValue;
    std::function<uint32_t(float)> getColor;
    std::function<uint32_t(const Cell&, const Simulation&)> getCellColor;
    std::function<void(float)> drawTooltip;
    std::function<void(ImDrawList*, ImVec2, float, float)> drawCustomGradient;
};

class GUI {
public:
    GUI(Simulation& sim);
    ~GUI();
    
    void run();

private:
    Simulation& simulation;
    SDL_Window* window;
    SDL_GLContext gl_context;
    
    std::vector<ViewModeHandler> viewHandlers;
    void initViewHandlers();

    void renderImGui();
    uint32_t getHeatmapColor(float value); 
    void drawLegend(); 
    void renderGeneWindow(); 
    void renderFileMenu(); 
    
    unsigned int gridTexture; 
    std::vector<uint32_t> pixelBuffer;

    enum ViewMode {
        VIEW_CLASSIC = 0,
        VIEW_ANIMALS_ONLY,
        VIEW_PLANTS_ONLY,
        VIEW_HEATMAP_ENERGY,
        VIEW_HEATMAP_FERTILITY,
        VIEW_HEATMAP_AGE,
        VIEW_HEATMAP_DIET,
        VIEW_HEATMAP_SIZE,
        VIEW_HEATMAP_SPEED,
        VIEW_HEATMAP_POWER,
        VIEW_HEATMAP_THRESHOLD,
        VIEW_HEATMAP_MUTABILITY,
        VIEW_HEATMAP_IMPULSIVITY,
        VIEW_HEATMAP_SIGHT,
        VIEW_HEATMAP_SMELL,
        VIEW_HEATMAP_SOCIAL,
        VIEW_HEATMAP_ALTRUISM,
        VIEW_SPECIES
    };
    int currentViewMode = VIEW_CLASSIC;
        
    int animalsToAdd = 500;
    int plantsToAdd = 5000;
    
    bool isPaused = false;
    bool vsyncEnabled = true;
    std::atomic<double> lastTickTimeMs{0.0};
    char loadPathBuffer[256] = "";

    // --- Переменные для интерактивной подсветки тепловых карт ---
    bool isHighlighting = false;
    float highlightValue = 0.5f;
    float highlightDeviation = 0.1f;
	float currentHighlightPercentage = 0.0f;

    // --- АСИНХРОННОСТЬ, МНОГОПОТОЧНОСТЬ И ОЧЕРЕДЬ КОМАНД ---
    std::thread simThread;
    std::atomic<bool> simRunning{false};
    
    std::mutex actionMutex; // Очень быстрый мутекс только для очереди команд
    std::queue<std::function<void()>> actionQueue; // Очередь задач для ядра
    
    std::mutex snapMutex; // Блокировка копии для отрисовки
    std::vector<Cell> snapGrid;
    int snapTick = 0;
    // Размер сетки на момент снимка snapGrid - restart() может менять
    // simulation.getWidth()/getHeight() в любой момент на потоке симуляции;
    // без своей копии, зафиксированной РЯДОМ со снимком сетки под тем же
    // мьютексом, GUI-поток мог прочитать уже новый (больший) размер, но
    // ещё старый (меньший) guiGrid/pixelBuffer - и выйти за границы буфера.
    int snapWidth = 0;
    int snapHeight = 0;
    std::atomic<bool> snapshotRequested{true};

    std::vector<Cell> guiGrid;
    int guiTick = 0;
    int guiWidth = 0;
    int guiHeight = 0;

    std::atomic<double> actualTPS{0.0};
    int ticksSinceLastTPS = 0;
    std::chrono::high_resolution_clock::time_point lastTPSMeasurementTime;
    
    void simLoop(); // Фоновый бесконечный цикл расчетов
    // ---------------------------------------

    // Кеш статистики генов
    int lastStatTick = -1;
    bool forceStatsUpdate = true;
    std::map<std::string, GeneStats> geneStatsCache;
    template <typename T>
    struct RingBuffer {
        std::vector<T> data;
        int offset = 0;
        
        void push_back(const T& value, int max_size) {
            if (data.size() < max_size) {
                data.push_back(value);
            } else {
                data[offset] = value;
                offset = (offset + 1) % max_size;
            }
        }
        
        void clear() {
            data.clear();
            offset = 0;
        }
        
        int size() const {
            return static_cast<int>(data.size());
        }
        
        T* get_data() {
            return data.data();
        }
    };

	struct GeneHistory {
        RingBuffer<float> min_vals;
        RingBuffer<float> median_vals;
        RingBuffer<float> max_vals;
    };
    std::map<std::string, GeneHistory> geneHistoryCache; // История для графиков
    std::map<std::string, bool> genePlotExpanded;

    // Векторы истории для графика
    int maxHistory = 1000;
    int lastRecordedTick = -1;
    RingBuffer<float> historyTicks;
    RingBuffer<float> historyAnimals;
    RingBuffer<float> historyHerbivores;
    RingBuffer<float> historyOmnivores;
    RingBuffer<float> historyCarnivores;
    RingBuffer<float> historyPlants;

    // --- Система наблюдения за особью и потомством ---
    bool show_tracker_window = false;
    uint32_t selected_dynasty_row_id = 0;
    GeneRadarChart radar_chart;

    // --- Система выделения ячеек на карте ---
    bool has_selected_cell = false;
    int selected_x = -1;
    int selected_y = -1;

    // --- Advanced Spawner sandbox tool ---
    bool show_spawner_tool = false;
    std::unique_ptr<AdvancedSpawner> spawner;

    // --- World Config Settings window ---
    bool show_config_window = false;
    std::unique_ptr<ConfigWindow> configWindow;
};
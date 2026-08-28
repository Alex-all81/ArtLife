#pragma once
#include "Agent.h"
#include <vector>
#include <string>
#include <random>
#include <map>

// Структура для хранения статистики популяции (для GUI)
struct GeneStats {
    float min_val = 0.0f;
    float max_val = 0.0f;
    float median = 0.0f;
};

class Simulation {
public:
    Simulation(const std::string& configFile);
    ~Simulation();
    
    void update();
    const std::vector<Cell>& getGrid() const { return *currentGrid; }
    
    int getWidth() const { return width; }
    int getHeight() const { return height; }
    int getTick() const { return tick; }
    
    float sunlight_base;
    float min_sunlight = 0.5f;
    float max_sunlight = 2.5f;
    bool seasons_enabled = false;
    int seasons_period = 1000;
    float fertility_decay;
    float mutation_step;
    float replace_factor;
    float initial_herbivore_ratio;
    int maxAge{250};
    
    // --- Настраиваемые биологические константы мира ---
    float const_maturation_mult = 12.0f;          // Коэффициент времени созревания
    float const_maturation_add = 10.0f;           // Базовое слагаемое созревания
    float const_lifespan_mult = 5.0f;             // Коэффициент квадратичной компенсации возраста
    float const_coop_mult = 0.3f;                 // Коэффициент кооперации в бою
    float const_altruism_threshold = 0.1f;        // Порог альтруизма для дележа
    float const_altruism_parent_threshold = 0.6f; // Порог энергии родителя для дележа
    float const_altruism_parent_reserve = 0.5f;   // Резерв энергии родителя
    float const_altruism_transfer_mult = 0.3f;    // Доля передаваемой энергии
    float const_altruism_target_threshold = 0.5f; // Максимальная сытость цели для помощи
    float const_child_eff_boost = 0.5f;           // Базовая эффективность детской диеты
    float const_drag_mult = 2.5f;                 // Множитель сопротивления движению
    
    int record_interval;
    std::string records_dir;
    std::string saves_dir;
    
    void addAnimals(int count);
    void addPlants(int count);
    void restart(const std::string& configFile);
    void removeAnimals(int count);
    void removePlants(int count);
    // Сериализация
    void saveSnapshot(const std::string& filepath);
    bool loadSnapshot(const std::string& filepath);
    
    // Статистика генов
    std::map<std::string, GeneStats> getGeneStatistics() const;
    
private:
    int width, height;
    int tick = 0;
    
    std::vector<Cell> gridA;
    std::vector<Cell> gridB;
    
    std::vector<Cell>* currentGrid;
    std::vector<Cell>* nextGrid;
    
    std::vector<int> cellIndices;
    std::vector<int> chunkIndices;
    int num_threads = 1;
    std::string session_id;
    
    void processCell(int x, int y, std::mt19937& rng, std::atomic<bool>* animalKilled);
    void processPlantsFlat(int idx, int x, int y, std::mt19937& rng);
    void ensureDirectoriesExist();
};

float getMetabolicRate(const Animal& a);
void deductMoveEnergy(Animal& a, float speed);
float getCooperationBoost(const Animal& a, int x, int y, int width, int height, const std::vector<Cell>& grid, int skip_id);
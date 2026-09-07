#pragma once
#include "Agent.h"
#include "WorldConfig.h"
#include "DynastyTracker.h"
#include <vector>
#include <string>
#include <random>
#include <map>
#include <mutex>
#include <utility>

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
    // Путь к JSON-файлу, из которого сейчас загружен config (конструктор/restart() его обновляют).
    // Используется UI, чтобы Apply/Restart всегда работали с текущим экземпляром конфига,
    // а не с общим config.json по умолчанию.
    const std::string& getConfigPath() const { return configPath; }
    
    std::atomic<uint64_t> cumulative_animal_count{0};
    std::atomic<uint32_t> next_animal_id{1};
    
    // --- Потокобезопасный трекер династии особи ---
    DynastyTracker dynasty_tracker;
    void setTrackedPatriarch(uint32_t id, int x, int y);
    
    // --- Конфигурация мира ---
    WorldConfig config;
    
    void addAnimals(int count);
    void addPlants(int count);
    void spawnAnimalAt(int x, int y, const Genes& genes, bool overwrite = false);
    void spawnPlantAt(int x, int y, const Genes& genes, int count, bool overwrite = false);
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
    std::string configPath;
    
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
void deductMoveEnergy(Animal& a, float speed, const Simulation& sim);
float getCooperationBoost(const Animal& a, int x, int y, int width, int height, const std::vector<Cell>& grid, int skip_id, const Simulation& sim);
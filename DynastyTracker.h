#pragma once
#include "Agent.h"
#include <vector>
#include <unordered_set>
#include <mutex>
#include <algorithm>

struct TrackedAnimalInfo {
    uint32_t id = 0;
    uint32_t parent_id = 0;
    Genes genes;
    uint8_t species_signature = 0;
    int birth_tick = 0;
    int age = 0;
    float energy = 0.0f;
    float actual_size = 0.0f;
    int max_age = 0;
    bool alive = false;
    int last_x = -1;
    int last_y = -1;
    DeathReason death_reason = DeathReason::ALIVE;
};

class DynastyTracker {
private:
    uint32_t patriarch_id = 0;
    std::vector<TrackedAnimalInfo> history;
    std::unordered_set<uint32_t> dynasty_ids;
    mutable std::mutex mtx;

public:
    DynastyTracker() = default;

    void setPatriarch(uint32_t id, const Animal& p, int tick, int x, int y) {
        std::lock_guard<std::mutex> lock(mtx);
        patriarch_id = id;
        history.clear();
        dynasty_ids.clear();

        if (id != 0) {
            TrackedAnimalInfo info;
            info.id = p.id;
            info.parent_id = p.parent_id;
            info.genes = p.genes;
            info.species_signature = p.species_signature;
            info.birth_tick = p.birth_tick;
            info.age = p.age;
            info.energy = p.energy;
            info.actual_size = p.actual_size;
            info.max_age = p.max_age;
            info.alive = p.alive;
            info.last_x = x;
            info.last_y = y;
            info.death_reason = p.death_reason;

            history.push_back(info);
            dynasty_ids.insert(id);
        }
    }

    uint32_t getPatriarchId() const {
        std::lock_guard<std::mutex> lock(mtx);
        return patriarch_id;
    }

    void handleBirth(const Animal& child, int tick, int x, int y) {
        std::lock_guard<std::mutex> lock(mtx);
        if (patriarch_id == 0) return;

        // Обязательно проверяем parent_id != 0, чтобы новые стартовые особи не привязывались к вымершим династиям!
        if (child.parent_id == 0) return;

        // Если родитель в династии, добавляем ребенка
        if (dynasty_ids.find(child.parent_id) != dynasty_ids.end()) {
            if (dynasty_ids.find(child.id) == dynasty_ids.end()) {
                TrackedAnimalInfo info;
                info.id = child.id;
                info.parent_id = child.parent_id;
                info.genes = child.genes;
                info.species_signature = child.species_signature;
                info.birth_tick = tick;
                info.age = child.age;
                info.energy = child.energy;
                info.actual_size = child.actual_size;
                info.max_age = child.max_age;
                info.alive = true;
                info.last_x = x;
                info.last_y = y;
                info.death_reason = DeathReason::ALIVE;

                history.push_back(info);
                dynasty_ids.insert(child.id);
            }
        }
    }

    void handleDeath(uint32_t id, DeathReason reason, int x, int y, float energy) {
        std::lock_guard<std::mutex> lock(mtx);
        if (patriarch_id == 0) return;

        if (dynasty_ids.find(id) != dynasty_ids.end()) {
            auto it = std::find_if(history.begin(), history.end(), [id](const TrackedAnimalInfo& info) {
                return info.id == id;
            });
            if (it != history.end() && it->alive) {
                it->alive = false;
                it->death_reason = reason;
                it->last_x = x;
                it->last_y = y;
                it->energy = energy; // Сохраняем энергию на момент смерти
            }
        }
    }

    void handleMove(uint32_t id, int x, int y, int age, float energy, float actual_size, int max_age) {
        std::lock_guard<std::mutex> lock(mtx);
        if (patriarch_id == 0) return;

        if (dynasty_ids.find(id) != dynasty_ids.end()) {
            auto it = std::find_if(history.begin(), history.end(), [id](const TrackedAnimalInfo& info) {
                return info.id == id;
            });
            if (it != history.end() && it->alive) {
                it->last_x = x;
                it->last_y = y;
                it->age = age;
                it->energy = energy;
                it->actual_size = actual_size;
                it->max_age = max_age;
            }
        }
    }

    std::vector<TrackedAnimalInfo> getHistorySnapshot() const {
        std::lock_guard<std::mutex> lock(mtx);
        return history;
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mtx);
        patriarch_id = 0;
        history.clear();
        dynasty_ids.clear();
    }
};

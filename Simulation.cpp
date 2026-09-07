#include "Simulation.h"
#include <fstream>
#include <execution>
#include <algorithm>
#include <filesystem>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <memory>
#include <thread>
#include <nlohmann/json.hpp>

namespace fs = std::filesystem;

namespace {

float getRandFloat(std::mt19937& rng) {
    return (float)(rng() % 1000) / 1000.0f;
}

uint8_t calculateSpeciesSignature(const Genes& genes) {
    int dietBin   = std::clamp(static_cast<int>(genes.dietBias * 4.0f), 0, 3); // 2 бита
    int sizeBin   = (genes.size > 4.0f) ? 2 : ((genes.size > 1.5f) ? 1 : 0);   // 2 бита
    int socialBin = (genes.socialBias > 0.3f) ? 1 : 0;                         // 1 бит
    
    return static_cast<uint8_t>((dietBin << 3) | (sizeBin << 1) | socialBin);
}

struct BehaviorContext {
    Simulation& sim;
    Animal& animal;
    int x, y;
    int width, height;
    const std::vector<Cell>& currentGrid;
    std::vector<Cell>& nextGrid;
    std::mt19937& rng;
    float sunlight_base;
    float fertility_decay;
    float mutation_step;
    float replace_factor;
    float base_max_age;
    float veg_shadow;
    float plant_shadow;
    std::atomic<bool>* animalKilled;
};

// ==========================================
// 1. Вспомогательные функции метаболизма
// ==========================================

} // namespace

float getMetabolicRate(const Animal& a) {
    // Закон Клейбера: базовый метаболизм масштабируется сублинейно к размеру (степень 0.75)
    float base_metabolism = std::pow(a.actual_size, 0.75f) * 0.15f;
    float sensory_cost = (a.genes.sight + a.genes.smell) * 0.2f;
    return base_metabolism + sensory_cost + 0.3f;
}

bool isDead(const Animal& a) {
    return a.energy <= 0.0f || a.age >= a.max_age;
}

namespace {

void processMetabolism(BehaviorContext& ctx) {
    ctx.animal.age++;
    
    // --- Расчет онтогенеза (актуального размера) ---
    if (ctx.animal.isMature()) {
        ctx.animal.actual_size = ctx.animal.genes.size;
    } else {
        float progress = (float)ctx.animal.age / (float)ctx.animal.maturation_age;
        ctx.animal.actual_size = ctx.animal.genes.size * (0.2f + 0.8f * progress);
    }
    
    ctx.animal.energy = std::max(0.0f, ctx.animal.energy - getMetabolicRate(ctx.animal));
}

void handleDeath(BehaviorContext& ctx, float maxEnergy) {
    int idx = ctx.y * ctx.width + ctx.x;
    float remaining_energy = std::max(0.0f, ctx.animal.energy);
    float biomass_energy = ctx.animal.actual_size * 0.5f;
    while (ctx.nextGrid[idx].lock.test_and_set(std::memory_order_acquire));
    ctx.nextGrid[idx].carrion += remaining_energy * 0.5f + biomass_energy * 0.2f;
    ctx.nextGrid[idx].fertility += remaining_energy * 0.2f + biomass_energy * 0.1f;
    ctx.nextGrid[idx].lock.clear(std::memory_order_release);
}

// ==========================================
// 2. Вспомогательные функции питания
// ==========================================

float getHerbivoreEfficiency(const Animal& a, const Simulation& sim) {
    if (!a.isMature()) {
        // Детская диета: все малыши могут переваривать траву с эффективностью не менее child_eff_boost
        return std::max(sim.config.child_eff_boost, 0.8f - 0.6f * a.genes.dietBias);
    }
    return 0.8f - 0.6f * a.genes.dietBias;
}

float getCarnivoreEfficiency(const Animal& a, const Simulation& sim) {
    if (!a.isMature()) {
        // Детская диета: все малыши могут кушать мясо/падаль с эффективностью не менее child_eff_boost
        return std::max(sim.config.child_eff_boost, 0.2f + 0.6f * a.genes.dietBias);
    }
    return 0.2f + 0.6f * a.genes.dietBias;
}

void eatPlants(BehaviorContext& ctx, Cell& cCell, bool& ate) {
    float herbEff = getHerbivoreEfficiency(ctx.animal, ctx.sim);
    bool can_eat = !ctx.animal.isMature() || (ctx.animal.genes.dietBias < 1.0f);
    if (!can_eat || cCell.plant_count == 0 || herbEff <= 0.0f) return;
    
    int max_plants_to_eat = std::clamp(static_cast<int>(ctx.animal.actual_size), 1, static_cast<int>(cCell.plant_count));
    float maxEnergy = ctx.animal.actual_size * 10.0f;
    float energy_needed = maxEnergy - ctx.animal.energy;
    
    if (energy_needed <= 0.0f) return;
    
    float E_avg = cCell.plant_energy / cCell.plant_count;
    float energy_per_plant = E_avg * herbEff;
    
    if (energy_per_plant <= 0.0f) return;
    
    int plants_eaten = std::clamp(static_cast<int>(std::ceil(energy_needed / energy_per_plant)), 1, max_plants_to_eat);
    
    ctx.animal.energy += plants_eaten * energy_per_plant;
    cCell.plant_count -= plants_eaten;
    cCell.plant_energy = std::max(0.0f, cCell.plant_energy - plants_eaten * E_avg);
    ate = true;
}

void eatCarrion(BehaviorContext& ctx, Cell& cCell, bool& ate) {
    float carnEff = getCarnivoreEfficiency(ctx.animal, ctx.sim);
    bool can_eat = !ctx.animal.isMature() || (ctx.animal.genes.dietBias > 0.0f);
    if (!can_eat || cCell.carrion <= 0.0f || carnEff <= 0.0f) return;
    
    float maxEnergy = ctx.animal.actual_size * 10.0f;
    float maxEatAmount = (maxEnergy - ctx.animal.energy) / carnEff;
    float eatAmount = std::min({ carnEff * cCell.carrion, maxEatAmount, cCell.carrion });
    
    if (eatAmount > 0.0f) {
        ctx.animal.energy += eatAmount * carnEff;
        int idx = ctx.y * ctx.width + ctx.x;
        while (ctx.nextGrid[idx].lock.test_and_set(std::memory_order_acquire));
        ctx.nextGrid[idx].carrion = std::max(0.0f, ctx.nextGrid[idx].carrion - eatAmount);
        ctx.nextGrid[idx].lock.clear(std::memory_order_release);
        ate = true;
    }
}

void shareEnergyAltruistically(BehaviorContext& ctx) {
    if (ctx.animal.genes.altruism <= ctx.sim.config.altruism_threshold || ctx.animal.genes.socialBias <= 0.0f) return;
    
    float maxEnergy = ctx.animal.actual_size * 10.0f;
    // Делимся только если у самого взрослого есть избыток сытости
    if (ctx.animal.energy < maxEnergy * ctx.sim.config.altruism_parent_threshold) return;
    
    float pool = ctx.animal.energy - (maxEnergy * ctx.sim.config.altruism_parent_reserve); // резервируем себе часть сытости
    float share_amount = pool * ctx.animal.genes.altruism * ctx.sim.config.altruism_transfer_mult; // отдаем порцию сытости
    
    if (share_amount <= 0.1f) return;
    
    // Ищем самого голодного сородича из своего клана на соседних клетках
    int best_ally_idx = -1;
    float lowest_energy_ratio = 1.0f;
    
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) continue;
            int ax = (ctx.x + dx + ctx.width) % ctx.width;
            int ay = (ctx.y + dy + ctx.height) % ctx.height;
            int aIdx = ay * ctx.width + ax;
            
            Cell& nCell = const_cast<Cell&>(ctx.currentGrid[aIdx]);
            if (nCell.animal.alive && nCell.animal.id != ctx.animal.id) {
                if (nCell.animal.species_signature == ctx.animal.species_signature) {
                    float ally_max = nCell.animal.actual_size * 10.0f;
                    float ratio = nCell.animal.energy / ally_max;
                    if (ratio < lowest_energy_ratio && ratio < ctx.sim.config.altruism_target_threshold) { // помогаем только тем, кто сыт менее порога
                        lowest_energy_ratio = ratio;
                        best_ally_idx = aIdx;
                    }
                }
            }
        }
    }
    
    if (best_ally_idx != -1) {
        // Передаем энергию голодному сородичу (детенышу или раненому товарищу)
        Cell& targetCell = const_cast<Cell&>(ctx.currentGrid[best_ally_idx]);
        while (ctx.nextGrid[best_ally_idx].lock.test_and_set(std::memory_order_acquire));
        
        float target_max = targetCell.animal.actual_size * 10.0f;
        float space = target_max - targetCell.animal.energy;
        float actual_transferred = std::min(share_amount, space);
        
        if (actual_transferred > 0.0f) {
            targetCell.animal.energy += actual_transferred;
            ctx.animal.energy -= actual_transferred;
        }
        ctx.nextGrid[best_ally_idx].lock.clear(std::memory_order_release);
    }
}

void processFeeding(BehaviorContext& ctx, bool& ate) {
    int idx = ctx.y * ctx.width + ctx.x;
    Cell& cCell = const_cast<Cell&>(ctx.currentGrid[idx]);
    
    eatPlants(ctx, cCell, ate);
    if (!ate) {
        eatCarrion(ctx, cCell, ate);
    }
    
    shareEnergyAltruistically(ctx);
}

// ==========================================
// 3. Вспомогательные функции мутации и размножения
// ==========================================

void mutateGene(Genes& genes, GeneId id, std::mt19937& rng, float mutability, float mutation_step, float replace_factor) {
    float& val = genes[id];
    float min_v = getGeneMin(id);
    float max_v = getGeneMax(id);
    float r1 = getRandFloat(rng);
    
    if (r1 < mutability * replace_factor) {
        val = min_v + getRandFloat(rng) * (max_v - min_v);
    } else {
        float r2 = getRandFloat(rng);
        if (r2 < mutability) {
            float step = (getRandFloat(rng) - 0.5f) * 2.0f * (mutation_step * (max_v - min_v));
            val = std::clamp(val + step, min_v, max_v);
        }
    }
}

void mutateGenes(Genes& childGenes, std::mt19937& rng, float mutation_step, float replace_factor) {
    for (int i = 0; i < static_cast<int>(GeneId::Count); ++i) {
        mutateGene(childGenes, static_cast<GeneId>(i), rng, childGenes.mutability, mutation_step, replace_factor);
    }
}

int spawnChild(BehaviorContext& ctx, const Animal& child) {
    int dx = (ctx.rng() % 3) - 1;
    int dy = (ctx.rng() % 3) - 1;
    int nIdx = ((ctx.y + dy + ctx.height) % ctx.height) * ctx.width + ((ctx.x + dx + ctx.width) % ctx.width);
    
    int spawnedIdx = -1;
    while (ctx.nextGrid[nIdx].lock.test_and_set(std::memory_order_acquire));
    if (!ctx.nextGrid[nIdx].animal.alive) {
        ctx.nextGrid[nIdx].animal = child;
        spawnedIdx = nIdx;
    }
    ctx.nextGrid[nIdx].lock.clear(std::memory_order_release);
    return spawnedIdx;
}

void handleReproduction(BehaviorContext& ctx, float maxEnergy) {
    if (!ctx.animal.isMature()) return;
    if (ctx.animal.energy < maxEnergy * ctx.animal.genes.threshold) return;
    
    Animal child = ctx.animal;
    child.id = ctx.sim.next_animal_id.fetch_add(1, std::memory_order_relaxed);
    child.age = 0;
    child.orig_idx = -1;
    child.parent_id = ctx.animal.id;
    child.birth_tick = ctx.sim.getTick();
    
    mutateGenes(child.genes, ctx.rng, ctx.mutation_step, ctx.replace_factor);
    child.maturation_age = static_cast<int>(child.genes.size * ctx.sim.config.maturation_mult) + ctx.sim.config.maturation_add;
    child.actual_size = child.genes.size * 0.2f;
    child.species_signature = calculateSpeciesSignature(child.genes);
    
    float child_max_energy = child.actual_size * 10.0f;
    child.energy = child_max_energy;
    
    float repro_cost = child_max_energy;
    if (ctx.animal.energy <= repro_cost + 1.0f) return;
    
    float rand_bonus = getRandFloat(ctx.rng) * (ctx.sim.config.base_max_age * 0.5f);
    child.max_age = ctx.sim.config.base_max_age + static_cast<int>(child.genes.size * child.genes.size * ctx.sim.config.lifespan_mult) + static_cast<int>(rand_bonus);
    
    int spawnedIdx = spawnChild(ctx, child);
    if (spawnedIdx != -1) {
        ctx.animal.energy -= repro_cost;
        ctx.sim.cumulative_animal_count++;
        if (child.is_tracked) {
            ctx.sim.dynasty_tracker.handleBirth(child, ctx.sim.getTick(), spawnedIdx % ctx.width, spawnedIdx / ctx.width);
        }
    }
}

// ==========================================
// 4. Навигация и сканирование окружения
// ==========================================

struct MovementTarget {
    int dx = 0;
    int dy = 0;
    bool valid = false;
};

bool isCellVisible(const BehaviorContext& ctx, float dist, int sight_range) {
    if (dist > sight_range) return false;
    float eff_sight_range = sight_range * (1.0f - ctx.veg_shadow);
    return dist <= eff_sight_range;
}

float getHerbivoreScore(const BehaviorContext& ctx, const Cell& tCell, bool can_see) {
    float score = tCell.plant_energy * (1.0f - ctx.animal.genes.dietBias) * 2.0f;
    
    if (can_see && tCell.animal.alive && tCell.animal.genes.dietBias > 0.4f) {
        if (tCell.animal.actual_size > ctx.animal.actual_size * 1.1f) {
            score -= ctx.animal.actual_size * 15.0f * (1.0f - ctx.animal.genes.dietBias);
        }
    }
    return score;
}

float getCarnivoreScore(const BehaviorContext& ctx, const Cell& tCell, bool can_see) {
    float score = 0.0f;
    if (can_see && tCell.animal.alive && tCell.animal.id != ctx.animal.id) {
        if (tCell.animal.actual_size < ctx.animal.actual_size * 0.9f || ctx.animal.genes.power > tCell.animal.genes.power * 1.1f) {
            score += tCell.animal.energy * ctx.animal.genes.dietBias * 3.0f;
        } else {
            score -= ctx.animal.actual_size * 5.0f * ctx.animal.genes.dietBias;
        }
    }
    if (tCell.carrion > 0.0f) {
        score += tCell.carrion * ctx.animal.genes.dietBias * 1.5f;
    }
    return score;
}

float getTargetScore(const BehaviorContext& ctx, const Cell& tCell, float d, bool can_see) {
    float score = 0.0f;
    if (ctx.animal.genes.dietBias < 0.5f) {
        score = getHerbivoreScore(ctx, tCell, can_see);
    } else {
        score = getCarnivoreScore(ctx, tCell, can_see);
    }
    
    // --- Социальное стайное движение ---
    if (can_see && tCell.animal.alive && tCell.animal.id != ctx.animal.id) {
        if (tCell.animal.species_signature == ctx.animal.species_signature) {
            score += ctx.animal.genes.socialBias * 5.0f;
        }
    }
    
    return score;
}

MovementTarget getDirectionToTarget(const BehaviorContext& ctx, int tx, int ty, float score) {
    int diff_x = tx - ctx.x;
    if (diff_x > ctx.width / 2) diff_x -= ctx.width;
    else if (diff_x < -ctx.width / 2) diff_x += ctx.width;
    
    int diff_y = ty - ctx.y;
    if (diff_y > ctx.height / 2) diff_y -= ctx.height;
    else if (diff_y < -ctx.height / 2) diff_y += ctx.height;
    
    int sign = (score > 0.0f) ? 1 : -1;
    MovementTarget target;
    target.dx = (diff_x > 0) ? sign : ((diff_x < 0) ? -sign : 0);
    target.dy = (diff_y > 0) ? sign : ((diff_y < 0) ? -sign : 0);
    target.valid = true;
    return target;
}

MovementTarget scanForTarget(const BehaviorContext& ctx) {
    int max_r = 1;
    
    float best_score = -1e9f;
    int best_tx = ctx.x, best_ty = ctx.y;
    bool found = false;
    
    for (int o_dy = -max_r; o_dy <= max_r; ++o_dy) {
        for (int o_dx = -max_r; o_dx <= max_r; ++o_dx) {
            if (o_dx == 0 && o_dy == 0) continue;
            
            int tx = (ctx.x + o_dx + ctx.width) % ctx.width;
            int ty = (ctx.y + o_dy + ctx.height) % ctx.height;
            
            const Cell& tCell = ctx.currentGrid[ty * ctx.width + tx];
            float score = getTargetScore(ctx, tCell, 1.0f, true);
            if (score != 0.0f) {
                if (score > best_score) {
                    best_score = score;
                    best_tx = tx;
                    best_ty = ty;
                    found = true;
                }
            }
        }
    }
    
    if (!found) return {0, 0, false};
    return getDirectionToTarget(ctx, best_tx, best_ty, best_score);
}

MovementTarget selectMoveDirection(const BehaviorContext& ctx, bool ate) {
    if (ate && getRandFloat(ctx.rng) >= ctx.animal.genes.impulsivity) {
        return {0, 0, true};
    }
    
    MovementTarget target = scanForTarget(ctx);
    if (target.valid) return target;
    
    MovementTarget random_target;
    random_target.dx = (ctx.rng() % 3) - 1;
    random_target.dy = (ctx.rng() % 3) - 1;
    random_target.valid = true;
    return random_target;
}

// ==========================================
// 5. Движение, Бой и Коллизии
// ==========================================

} // namespace

void deductMoveEnergy(Animal& a, float speed, const Simulation& sim) {
    // Базовая цена шага + прибавка скорости + сопротивление на основе МАССЫ (actual_size)
    float base_step_cost = 0.5f;
    float total_cost = base_step_cost + speed * 0.2f + a.actual_size * sim.config.drag_mult;
    
    a.energy = std::max(0.0f, a.energy - total_cost);
}

namespace {

void addCarrion(BehaviorContext& ctx, int idx, float amount) {
    while (ctx.nextGrid[idx].lock.test_and_set(std::memory_order_acquire));
    ctx.nextGrid[idx].carrion += amount;
    ctx.nextGrid[idx].lock.clear(std::memory_order_release);
}

void addCarrionAndFertility(BehaviorContext& ctx, int idx, float carrion, float fertility) {
    while (ctx.nextGrid[idx].lock.test_and_set(std::memory_order_acquire));
    ctx.nextGrid[idx].carrion += carrion;
    ctx.nextGrid[idx].fertility += fertility;
    ctx.nextGrid[idx].lock.clear(std::memory_order_release);
}

} // namespace

float getCooperationBoost(const Animal& a, int x, int y, int width, int height, const std::vector<Cell>& grid, int skip_id, const Simulation& sim) {
    if (a.genes.socialBias <= 0.0f) return 0.0f;
    
    float boost = 0.0f;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) continue;
            int nx = (x + dx + width) % width;
            int ny = (y + dy + height) % height;
            int nIdx = ny * width + nx;
            
            const Cell& nCell = grid[nIdx];
            if (nCell.animal.alive && nCell.animal.id != a.id && nCell.animal.id != skip_id) {
                if (nCell.animal.species_signature == a.species_signature && nCell.animal.genes.socialBias > 0.0f) {
                    float ally_power = nCell.animal.genes.power * nCell.animal.actual_size;
                    float synergy = nCell.animal.genes.socialBias * (1.0f + nCell.animal.genes.altruism) * sim.config.coop_mult;
                    boost += ally_power * synergy;
                }
            }
        }
    }
    return boost;
}

namespace {

void handleCombat(BehaviorContext& ctx, int nIdx, int curr_x, int curr_y, bool& moved, bool& attacker_survived, bool& ultimate_moved, int& ultimate_nIdx) {
    Animal prey = ctx.currentGrid[nIdx].animal;
    
    // --- Шанс побега на основе разницы скоростей ---
    float escape_chance = std::clamp(prey.genes.speed - ctx.animal.genes.speed * 0.5f, 0.0f, 0.85f);
    if (getRandFloat(ctx.rng) < escape_chance) {
        moved = false;
        return;
    }
    
    int prey_x = nIdx % ctx.width;
    int prey_y = nIdx / ctx.width;
    
    // Вычисляем непрерывный стадный буст для атаки и обороны
    float att_boost = getCooperationBoost(ctx.animal, ctx.x, ctx.y, ctx.width, ctx.height, ctx.currentGrid, prey.id, ctx.sim);
    float def_boost = getCooperationBoost(prey, prey_x, prey_y, ctx.width, ctx.height, ctx.currentGrid, ctx.animal.id, ctx.sim);
    
    float prey_sight_eff = prey.genes.sight * (1.0f - ctx.veg_shadow);
    float detect_prob = std::max(prey_sight_eff, prey.genes.smell);
    
    float dmg_att = ctx.animal.genes.power * ctx.animal.actual_size + att_boost;
    float dmg_def = def_boost;
    
    if (getRandFloat(ctx.rng) < detect_prob && getRandFloat(ctx.rng) > prey.genes.impulsivity) {
        dmg_def += prey.genes.power * prey.actual_size;
    }
    
    bool prey_dead = dmg_att > prey.actual_size * 0.8f;
    bool att_dead = dmg_def > ctx.animal.actual_size * 0.8f;
    moved = true;
    
    if (prey_dead && !att_dead) {
        ctx.animal.energy += prey.energy * 0.6f;
        curr_x = nIdx % ctx.width;
        curr_y = nIdx / ctx.width;
        ultimate_nIdx = nIdx;
        ultimate_moved = true;
        
        while (ctx.nextGrid[nIdx].lock.test_and_set(std::memory_order_acquire));
        if (!ctx.nextGrid[nIdx].animal.alive) {
            ctx.nextGrid[nIdx].animal = prey;
            ctx.nextGrid[nIdx].animal.alive = false;
            ctx.nextGrid[nIdx].animal.death_reason = DeathReason::COMBAT;
        }
        ctx.nextGrid[nIdx].lock.clear(std::memory_order_release);
        
        if (prey.is_tracked) {
            ctx.sim.dynasty_tracker.handleDeath(prey.id, DeathReason::COMBAT, nIdx % ctx.width, nIdx / ctx.width, prey.energy);
        }
        
        addCarrion(ctx, nIdx, prey.energy * 0.2f);
        if (ctx.animalKilled) {
            ctx.animalKilled[nIdx].store(true, std::memory_order_relaxed);
        }
    } else if (!prey_dead && att_dead) {
        attacker_survived = false;
        int deathIdx = curr_y * ctx.width + curr_x;
        
        while (ctx.nextGrid[deathIdx].lock.test_and_set(std::memory_order_acquire));
        if (!ctx.nextGrid[deathIdx].animal.alive) {
            ctx.nextGrid[deathIdx].animal = ctx.animal;
            ctx.nextGrid[deathIdx].animal.alive = false;
            ctx.nextGrid[deathIdx].animal.death_reason = DeathReason::COMBAT;
        }
        ctx.nextGrid[deathIdx].lock.clear(std::memory_order_release);
        
        if (ctx.animal.is_tracked) {
            ctx.sim.dynasty_tracker.handleDeath(ctx.animal.id, DeathReason::COMBAT, curr_x, curr_y, ctx.animal.energy);
        }
        
        addCarrionAndFertility(ctx, deathIdx, ctx.animal.energy * 0.8f, ctx.animal.energy * 0.2f);
    } else if (prey_dead && att_dead) {
        attacker_survived = false;
        int deathIdx = curr_y * ctx.width + curr_x;
        
        while (ctx.nextGrid[deathIdx].lock.test_and_set(std::memory_order_acquire));
        if (!ctx.nextGrid[deathIdx].animal.alive) {
            ctx.nextGrid[deathIdx].animal = ctx.animal;
            ctx.nextGrid[deathIdx].animal.alive = false;
            ctx.nextGrid[deathIdx].animal.death_reason = DeathReason::COMBAT;
        }
        ctx.nextGrid[deathIdx].lock.clear(std::memory_order_release);
        
        while (ctx.nextGrid[nIdx].lock.test_and_set(std::memory_order_acquire));
        if (!ctx.nextGrid[nIdx].animal.alive) {
            ctx.nextGrid[nIdx].animal = prey;
            ctx.nextGrid[nIdx].animal.alive = false;
            ctx.nextGrid[nIdx].animal.death_reason = DeathReason::COMBAT;
        }
        ctx.nextGrid[nIdx].lock.clear(std::memory_order_release);
        
        if (ctx.animal.is_tracked) {
            ctx.sim.dynasty_tracker.handleDeath(ctx.animal.id, DeathReason::COMBAT, curr_x, curr_y, ctx.animal.energy);
        }
        if (prey.is_tracked) {
            ctx.sim.dynasty_tracker.handleDeath(prey.id, DeathReason::COMBAT, nIdx % ctx.width, nIdx / ctx.width, prey.energy);
        }
        
        addCarrionAndFertility(ctx, deathIdx, ctx.animal.energy * 0.8f, 0.0f);
        addCarrionAndFertility(ctx, nIdx, prey.energy * 0.8f, 0.0f);
        if (ctx.animalKilled) {
            ctx.animalKilled[nIdx].store(true, std::memory_order_relaxed);
        }
    } else {
        moved = false;
    }
}

bool writeToBackupCell(BehaviorContext& ctx, int idx) {
    while (ctx.nextGrid[idx].lock.test_and_set(std::memory_order_acquire));
    bool success = false;
    if (!ctx.nextGrid[idx].animal.alive) {
        ctx.nextGrid[idx].animal = ctx.animal;
        success = true;
    } else {
        ctx.nextGrid[idx].carrion += ctx.animal.energy * 0.8f;
        ctx.nextGrid[idx].fertility += ctx.animal.energy * 0.2f;
        
        // Животное погибает в результате коллизии движения (раздавлено/вытеснено)
        if (ctx.animal.is_tracked) {
            ctx.sim.dynasty_tracker.handleDeath(ctx.animal.id, DeathReason::STARVATION, ctx.x, ctx.y, ctx.animal.energy);
        }
    }
    ctx.nextGrid[idx].lock.clear(std::memory_order_release);
    return success;
}

void finalizeMovementPosition(BehaviorContext& ctx, bool ultimate_moved, int ultimate_nIdx) {
    int orig_idx = ctx.y * ctx.width + ctx.x;
    bool written = false;
    int final_idx = orig_idx;
    
    if (ultimate_moved) {
        if (!ctx.nextGrid[ultimate_nIdx].lock.test_and_set(std::memory_order_acquire)) {
            if (!ctx.nextGrid[ultimate_nIdx].animal.alive) {
                ctx.nextGrid[ultimate_nIdx].animal = ctx.animal;
                written = true;
                final_idx = ultimate_nIdx;
            }
            ctx.nextGrid[ultimate_nIdx].lock.clear(std::memory_order_release);
        }
    }
    
    bool survived = true;
    if (!written) {
        survived = writeToBackupCell(ctx, orig_idx);
        final_idx = orig_idx;
    }
    
    // Синхронно обновляем данные особи в трекере династии, только если оно выжило
    if (survived && ctx.animal.is_tracked) {
        ctx.sim.dynasty_tracker.handleMove(
            ctx.animal.id, 
            final_idx % ctx.width, 
            final_idx / ctx.width, 
            ctx.animal.age, 
            ctx.animal.energy, 
            ctx.animal.actual_size, 
            ctx.animal.max_age
        );
    }
}

void performMovementAndCombat(BehaviorContext& ctx, bool ate) {
    int curr_x = ctx.x, curr_y = ctx.y;
    bool attacker_survived = true;
    bool ultimate_moved = false;
    int ultimate_nIdx = ctx.y * ctx.width + ctx.x;
    
    // Шанс совершить шаг на этом тике зависит от гена скорости (0.0 = 0% шанс, 1.0 = 100% шанс)
    if (getRandFloat(ctx.rng) < ctx.animal.genes.speed) {
        MovementTarget target = selectMoveDirection(ctx, ate);
        if (target.dx != 0 || target.dy != 0) {
            deductMoveEnergy(ctx.animal, ctx.animal.genes.speed, ctx.sim);
            if (ctx.animal.energy <= 0) {
                attacker_survived = false;
                int deathIdx = curr_y * ctx.width + curr_x;
                
                while (ctx.nextGrid[deathIdx].lock.test_and_set(std::memory_order_acquire));
                if (!ctx.nextGrid[deathIdx].animal.alive) {
                    ctx.nextGrid[deathIdx].animal = ctx.animal;
                    ctx.nextGrid[deathIdx].animal.alive = false;
                    ctx.nextGrid[deathIdx].animal.death_reason = DeathReason::STARVATION;
                }
                ctx.nextGrid[deathIdx].lock.clear(std::memory_order_release);
                
                if (ctx.animal.is_tracked) {
                    ctx.sim.dynasty_tracker.handleDeath(ctx.animal.id, DeathReason::STARVATION, curr_x, curr_y, ctx.animal.energy);
                }

                float biomass_energy = ctx.animal.actual_size * 0.5f;
                addCarrionAndFertility(ctx, deathIdx, biomass_energy * 0.2f, biomass_energy * 0.1f);
            } else {
                int nIdx = ((curr_y + target.dy + ctx.height) % ctx.height) * ctx.width + ((curr_x + target.dx + ctx.width) % ctx.width);
                bool moved = false;
                
                if (ctx.currentGrid[nIdx].animal.alive && ctx.currentGrid[nIdx].animal.id != ctx.animal.id) {
                    // Только хищники (dietBias >= 0.5) могут наступать на чужие занятые клетки, инициируя бой за них!
                    if (ctx.animal.genes.dietBias >= 0.5f) {
                        handleCombat(ctx, nIdx, curr_x, curr_y, moved, attacker_survived, ultimate_moved, ultimate_nIdx);
                    } else {
                        // Травоядные не могут наступать на занятые клетки - движение отменяется, остаемся на месте!
                        ultimate_nIdx = curr_y * ctx.width + curr_x;
                        ultimate_moved = false;
                    }
                } else {
                    curr_x = (curr_x + target.dx + ctx.width) % ctx.width;
                    curr_y = (curr_y + target.dy + ctx.height) % ctx.height;
                    ultimate_nIdx = nIdx;
                    ultimate_moved = true;
                }
                
                if (ctx.animal.energy >= ctx.animal.actual_size * 10.0f) {
                    ctx.animal.energy = ctx.animal.actual_size * 10.0f;
                }
            }
        }
    }
    
    if (attacker_survived) {
        finalizeMovementPosition(ctx, ultimate_moved, ultimate_nIdx);
    }
}

void processAnimalLifecycle(BehaviorContext& ctx) {
    processMetabolism(ctx);
    
    float maxEnergy = ctx.animal.actual_size * 10.0f;

    if (isDead(ctx.animal)) {
        if (ctx.animal.age >= ctx.animal.max_age) {
            ctx.animal.death_reason = DeathReason::OLD_AGE;
        } else {
            ctx.animal.death_reason = DeathReason::STARVATION;
        }
        
        int idx = ctx.y * ctx.width + ctx.x;
        while (ctx.nextGrid[idx].lock.test_and_set(std::memory_order_acquire));
        if (!ctx.nextGrid[idx].animal.alive) {
            ctx.nextGrid[idx].animal = ctx.animal;
            ctx.nextGrid[idx].animal.alive = false;
        }
        ctx.nextGrid[idx].lock.clear(std::memory_order_release);
        
        if (ctx.animal.is_tracked) {
            ctx.sim.dynasty_tracker.handleDeath(ctx.animal.id, ctx.animal.death_reason, ctx.x, ctx.y, ctx.animal.energy);
        }
        
        handleDeath(ctx, maxEnergy);
        return;
    }

    bool ate = false;
    processFeeding(ctx, ate);

    ctx.animal.energy = std::max(0.0f, std::min(ctx.animal.energy, maxEnergy));
    handleReproduction(ctx, maxEnergy);
    performMovementAndCombat(ctx, ate);
}

// ==========================================
// 6. Жизненный цикл растений
// ==========================================

void mutatePlantGenes(Genes& childGenes, std::mt19937& rng, float mutation_step, float replace_factor) {
    for (int i = 0; i < static_cast<int>(GeneId::Count); ++i) {
        GeneId id = static_cast<GeneId>(i);
        if (getGeneDescriptors()[i].is_plant_applicable) {
            mutateGene(childGenes, id, rng, childGenes.mutability, mutation_step, replace_factor);
        }
    }
}

} // namespace

Simulation::Simulation(const std::string& configFile) {
    configPath = configFile;
    config.loadFromFile(configFile);

    width = config.grid_width;
    height = config.grid_height;

    gridA.resize(width * height);
    gridB.resize(width * height);
    currentGrid = &gridA;
    nextGrid = &gridB;
    cellIndices.resize(width * height);
    std::iota(cellIndices.begin(), cellIndices.end(), 0);

    num_threads = std::max(1, (int)std::thread::hardware_concurrency() - 1);
    chunkIndices.resize(num_threads);
    std::iota(chunkIndices.begin(), chunkIndices.end(), 0);

    ensureDirectoriesExist();

    auto now = std::chrono::system_clock::now();
    auto in_time_t = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&in_time_t), "%Y%m%d_%H%M%S");
    session_id = ss.str();

    fs::create_directories(config.records_dir + "/" + session_id);
    
    // --- Сохраняем копию config.json в папку сессии! ---
    config.saveToFile(config.records_dir + "/" + session_id + "/config.json");

    addPlants(config.initial_plants);
    addAnimals(config.initial_animals);
}

Simulation::~Simulation() {
    std::string save_path = config.saves_dir + "/save_" + session_id + "_tick" + std::to_string(tick) + ".bin";
    saveSnapshot(save_path);
}

void Simulation::ensureDirectoriesExist() {
    fs::create_directories(config.records_dir);
    fs::create_directories(config.saves_dir);
}

void Simulation::addAnimals(int count) {
    std::mt19937 rng(std::random_device{}());
    for (int i = 0; i < count; ++i) {
        int idx = rng() % (width * height);
        if (!(*currentGrid)[idx].animal.alive) {
            Animal a;
            a.alive = true;
            a.id = next_animal_id.fetch_add(1, std::memory_order_relaxed);
            float rand_val = (float)(rng() % 100) / 100.0f;
            if (rand_val < config.initial_herbivore_ratio) {
                a.genes.dietBias = (float)(rng() % 30) / 100.0f;
            }
            else {
                a.genes.dietBias = 0.7f + (float)(rng() % 30) / 100.0f;
            }
            a.genes.socialBias = (float)(rng() % 200) / 100.0f - 1.0f;
            a.genes.altruism = (float)(rng() % 100) / 100.0f;
            
            a.maturation_age = static_cast<int>(a.genes.size * config.maturation_mult) + config.maturation_add;
            a.age = a.maturation_age;
            a.actual_size = a.genes.size;
            a.energy = a.actual_size * 10.0f * 0.5f;
            
            float rand_bonus = ((float)(rng() % 1000) / 1000.0f) * (config.base_max_age * 0.5f);
            a.max_age = config.base_max_age + static_cast<int>(a.genes.size * a.genes.size * config.lifespan_mult) + static_cast<int>(rand_bonus);
            
            a.species_signature = calculateSpeciesSignature(a.genes);
            (*currentGrid)[idx].animal = a;
            cumulative_animal_count++;
            }
            }
            }

void Simulation::spawnAnimalAt(int x, int y, const Genes& genes, bool overwrite) {
    if (x < 0 || x >= width || y < 0 || y >= height) return;
    int idx = y * width + x;
    if (overwrite || !(*currentGrid)[idx].animal.alive) {
        Animal a;
        a.alive = true;
        a.id = next_animal_id.fetch_add(1, std::memory_order_relaxed);
        a.genes = genes;
        
        a.maturation_age = static_cast<int>(a.genes.size * config.maturation_mult) + config.maturation_add;
        a.age = a.maturation_age;
        a.actual_size = a.genes.size;
        a.energy = a.actual_size * 10.0f * 0.5f;
        
        std::mt19937 rng(std::random_device{}());
        float rand_bonus = ((float)(rng() % 1000) / 1000.0f) * (config.base_max_age * 0.5f);
        a.max_age = config.base_max_age + static_cast<int>(a.genes.size * a.genes.size * config.lifespan_mult) + static_cast<int>(rand_bonus);
        
        a.species_signature = calculateSpeciesSignature(a.genes);
        (*currentGrid)[idx].animal = a;
        cumulative_animal_count++;
    }
}

void Simulation::spawnPlantAt(int x, int y, const Genes& genes, int count, bool overwrite) {
    if (x < 0 || x >= width || y < 0 || y >= height) return;
    int idx = y * width + x;
    if (overwrite || (*currentGrid)[idx].plant_count == 0) {
        (*currentGrid)[idx].plant_genes = genes;
        (*currentGrid)[idx].plant_count = std::clamp(count, 0, 255);
        (*currentGrid)[idx].plant_energy = genes.size * 10.0f * 0.5f * (*currentGrid)[idx].plant_count;
        (*currentGrid)[idx].fertility += 0.5f * (*currentGrid)[idx].plant_count;
    } else {
        int new_count = std::clamp((int)(*currentGrid)[idx].plant_count + count, 0, 255);
        (*currentGrid)[idx].plant_count = new_count;
        (*currentGrid)[idx].plant_energy = (*currentGrid)[idx].plant_genes.size * 10.0f * 0.5f * new_count;
        (*currentGrid)[idx].fertility += 0.5f * count;
    }
}

void Simulation::addPlants(int count) {
    std::mt19937 rng(std::random_device{}());
    for (int i = 0; i < count; ++i) {
        int idx = rng() % (width * height);
        if ((*currentGrid)[idx].plant_count < 255) {
            if ((*currentGrid)[idx].plant_count == 0) {
                Genes g;
                (*currentGrid)[idx].plant_genes = g;
                (*currentGrid)[idx].plant_energy = g.size * 10.0f * 0.5f;
                (*currentGrid)[idx].plant_count = 1;
            } else {
                float size = (*currentGrid)[idx].plant_genes.size;
                (*currentGrid)[idx].plant_energy += size * 10.0f * 0.5f;
                (*currentGrid)[idx].plant_count++;
            }
            (*currentGrid)[idx].fertility += 0.5f;
        }
    }
}

void Simulation::update() {
    if (config.seasons_enabled && config.seasons_period > 0) {
        float range = config.max_sunlight - config.min_sunlight;
        float mid = config.min_sunlight + range * 0.5f;
        float angle = 2.0f * 3.14159265f * (float)tick / (float)config.seasons_period;
        config.sunlight_base = mid + (range * 0.5f) * std::sin(angle);
    }

    std::for_each(std::execution::par_unseq, chunkIndices.begin(), chunkIndices.end(), [&](int chunkIdx) {
        int x_start = chunkIdx * (width / num_threads);
        int x_end = (chunkIdx == num_threads - 1) ? width : (chunkIdx + 1) * (width / num_threads);
        for (int y = 0; y < height; ++y) {
            for (int x = x_start; x < x_end; ++x) {
                int idx = y * width + x;
                if ((*currentGrid)[idx].animal.alive) {
                    (*currentGrid)[idx].animal.orig_idx = idx;
                }
            }
        }
    });

    int numCells = width * height;
    auto animalKilled = std::make_unique<std::atomic<bool>[]>(numCells);
    for (int i = 0; i < numCells; ++i) {
        animalKilled[i].store(false, std::memory_order_relaxed);
    }

    std::for_each(std::execution::par_unseq, chunkIndices.begin(), chunkIndices.end(), [&](int chunkIdx) {
        int x_start = chunkIdx * (width / num_threads);
        int x_end = (chunkIdx == num_threads - 1) ? width : (chunkIdx + 1) * (width / num_threads);
        for (int y = 0; y < height; ++y) {
            for (int x = x_start; x < x_end; ++x) {
                int idx = y * width + x;
                (*nextGrid)[idx].plant_count = 0;
                (*nextGrid)[idx].plant_energy = 0.0f;
                (*nextGrid)[idx].animal.alive = false;
                (*nextGrid)[idx].fertility = (*currentGrid)[idx].fertility * (1.0f - config.fertility_decay);
                (*nextGrid)[idx].carrion = (*currentGrid)[idx].carrion * 0.99f;
                (*nextGrid)[idx].fertility += (*currentGrid)[idx].carrion * 0.01f;
                (*nextGrid)[idx].lock.clear();
            }
        }
    });

    std::for_each(std::execution::par_unseq, chunkIndices.begin(), chunkIndices.end(), [&](int chunkIdx) {
        int x_start = chunkIdx * (width / num_threads);
        int x_end = (chunkIdx == num_threads - 1) ? width : (chunkIdx + 1) * (width / num_threads);
        std::mt19937 local_rng(tick * 0x1234567 + chunkIdx);
        for (int y = 0; y < height; ++y) {
            for (int x = x_start; x < x_end; ++x) {
                processCell(x, y, local_rng, animalKilled.get());
            }
        }
    });

    std::for_each(std::execution::par_unseq, chunkIndices.begin(), chunkIndices.end(), [&](int chunkIdx) {
        int x_start = chunkIdx * (width / num_threads);
        int x_end = (chunkIdx == num_threads - 1) ? width : (chunkIdx + 1) * (width / num_threads);
        for (int y = 0; y < height; ++y) {
            for (int x = x_start; x < x_end; ++x) {
                int idx = y * width + x;
                if ((*nextGrid)[idx].animal.alive) {
                    int orig = (*nextGrid)[idx].animal.orig_idx;
                    if (orig != -1 && animalKilled[orig].load(std::memory_order_relaxed)) {
                        float energy = (*nextGrid)[idx].animal.energy;
                        (*nextGrid)[idx].animal.alive = false;
                        (*nextGrid)[idx].animal.death_reason = DeathReason::COMBAT;
                        if ((*nextGrid)[idx].animal.is_tracked) {
                            dynasty_tracker.handleDeath((*nextGrid)[idx].animal.id, DeathReason::COMBAT, idx % width, idx / width, energy);
                        }
                        (*nextGrid)[idx].carrion += energy * 0.8f;
                        (*nextGrid)[idx].fertility += energy * 0.2f;
                    }
                }
            }
        }
    });

    std::swap(currentGrid, nextGrid);
    tick++;

    if (config.record_interval > 0 && tick % config.record_interval == 0) {
        std::string frame_path = config.records_dir + "/" + session_id + "/frame_" + std::to_string(tick) + ".bin";
        saveSnapshot(frame_path);
    }
}

void Simulation::processPlantsFlat(int idx, int x, int y, std::mt19937& rng) {
    const Cell& cCell = (*currentGrid)[idx];
    if (cCell.plant_count == 0) return;

    uint8_t new_count = cCell.plant_count;
    Genes new_genes = cCell.plant_genes;
    float pMaxEnergyPerPlant = new_genes.size * 10.0f;

    // 1. Рост растений (Нелинейное солнце и закон экспоненциального затенения Бугера)
    float sum_plant_size = new_count * new_genes.size;
    float light_fraction = std::exp(-sum_plant_size * 0.015f); // Закон Бугера — Ламберта — Бера
    float sun_eff = config.sunlight_base * config.sunlight_base;            // Квадратичная эффективность солнца
    
    float growth = sun_eff * (1.0f + cCell.fertility * 0.05f) * new_genes.power * light_fraction * new_count;
    float metabolic_loss = new_count * new_genes.size * 0.08f;
    
    float new_energy = cCell.plant_energy + growth - metabolic_loss;
    new_energy = std::min(new_energy, new_count * pMaxEnergyPerPlant);

    if (new_energy <= 0.0f) {
        new_energy = 0.0f;
        new_count = 0;
    }

    // 2. Размножение (Коллективный выброс семян)
    float repro_threshold = new_count * pMaxEnergyPerPlant * new_genes.threshold;

    if (new_count > 0 && new_energy >= repro_threshold) {
        float seed_cost = pMaxEnergyPerPlant * 0.4f;
        new_energy -= seed_cost;
        
        int dx = (rng() % 3) - 1;
        int dy = (rng() % 3) - 1;
        int nIdx = ((y + dy + height) % height) * width + ((x + dx + width) % width);
        
        while ((*nextGrid)[nIdx].lock.test_and_set(std::memory_order_acquire));
        if ((*nextGrid)[nIdx].plant_count < 255) {
            if ((*nextGrid)[nIdx].plant_count == 0) {
                Genes child_genes = new_genes;
                mutatePlantGenes(child_genes, rng, config.mutation_step, config.replace_factor);
                (*nextGrid)[nIdx].plant_genes = child_genes;
                (*nextGrid)[nIdx].plant_count = 1;
                (*nextGrid)[nIdx].plant_energy = seed_cost;
            } else {
                Genes child_genes = new_genes;
                mutatePlantGenes(child_genes, rng, config.mutation_step, config.replace_factor);
                
                int oldCount = (*nextGrid)[nIdx].plant_count;
                for (int i = 0; i < static_cast<int>(GeneId::Count); ++i) {
                    GeneId id = static_cast<GeneId>(i);
                    if (getGeneDescriptors()[i].is_plant_applicable) {
                        float oldVal = (*nextGrid)[nIdx].plant_genes[id];
                        float newVal = child_genes[id];
                        (*nextGrid)[nIdx].plant_genes[id] = (oldVal * oldCount + newVal) / (oldCount + 1);
                    }
                }
                (*nextGrid)[nIdx].plant_count++;
                (*nextGrid)[nIdx].plant_energy += seed_cost;
            }
        }
        (*nextGrid)[nIdx].lock.clear(std::memory_order_release);
    }

    // 3. Сохранение / Перенос в nextGrid
    if (new_count > 0 && new_energy > 0.0f) {
        float avg_energy = new_energy / new_count;
        float starve_limit = pMaxEnergyPerPlant * 0.15f;
        
        while (new_count > 0 && avg_energy < starve_limit) {
            new_count--;
            while ((*nextGrid)[idx].lock.test_and_set(std::memory_order_acquire));
            (*nextGrid)[idx].fertility += pMaxEnergyPerPlant * 0.1f;
            (*nextGrid)[idx].lock.clear(std::memory_order_release);
            
            new_energy = std::min(new_energy, new_count * pMaxEnergyPerPlant);
            
            if (new_count > 0) {
                avg_energy = new_energy / new_count;
            } else {
                new_energy = 0.0f;
                avg_energy = 0.0f;
            }
        }
    }

    if (new_count > 0 && new_energy > 0.0f) {
        while ((*nextGrid)[idx].lock.test_and_set(std::memory_order_acquire));
        if ((*nextGrid)[idx].plant_count == 0) {
            (*nextGrid)[idx].plant_count = new_count;
            (*nextGrid)[idx].plant_energy = new_energy;
            (*nextGrid)[idx].plant_genes = new_genes;
        } else {
            int oldCount = (*nextGrid)[idx].plant_count;
            int addCount = new_count;
            int totalCount = std::min(255, oldCount + addCount);
            
            for (int i = 0; i < static_cast<int>(GeneId::Count); ++i) {
                GeneId id = static_cast<GeneId>(i);
                if (getGeneDescriptors()[i].is_plant_applicable) {
                    float val1 = (*nextGrid)[idx].plant_genes[id];
                    float val2 = new_genes[id];
                    (*nextGrid)[idx].plant_genes[id] = (val1 * oldCount + val2 * addCount) / (oldCount + addCount);
                }
            }
            (*nextGrid)[idx].plant_count = totalCount;
            (*nextGrid)[idx].plant_energy += new_energy;
        }
        (*nextGrid)[idx].lock.clear(std::memory_order_release);
    } else {
        // Разложение до плодородия
        float max_biomass_energy = cCell.plant_count * cCell.plant_genes.size * 10.0f;
        while ((*nextGrid)[idx].lock.test_and_set(std::memory_order_acquire));
        (*nextGrid)[idx].fertility += max_biomass_energy * 0.1f;
        (*nextGrid)[idx].lock.clear(std::memory_order_release);
    }
}

void Simulation::processCell(int x, int y, std::mt19937& rng, std::atomic<bool>* animalKilled) {
    int idx = y * width + x;
    Cell& cCell = (*currentGrid)[idx];

    float sum_plant_size = cCell.plant_count * cCell.plant_genes.size;
    float veg_shadow = std::min(0.90f, sum_plant_size / 100.0f);
    float plant_shadow = 1.0f - std::exp(-sum_plant_size * 0.015f);

    bool animal_active = cCell.animal.alive;
    if (animal_active && animalKilled && animalKilled[idx].load(std::memory_order_relaxed)) {
        animal_active = false;
    }

    if (animal_active) {
        BehaviorContext ctx {
            *this,
            cCell.animal, x, y, width, height,
            *currentGrid, *nextGrid, rng,
            config.sunlight_base, config.fertility_decay, config.mutation_step, config.replace_factor,
            static_cast<float>(config.base_max_age), veg_shadow, plant_shadow,
            animalKilled
        };

        processAnimalLifecycle(ctx);
    }

    processPlantsFlat(idx, x, y, rng);
}

const uint32_t SNAPSHOT_MAGIC = 0x414C4946; // "ALIF" (Art Life)
const uint32_t SNAPSHOT_VERSION = 3; // версия формата с онтогенезом, макс возрастом и сквозным ID

void Simulation::saveSnapshot(const std::string& filepath) {
    std::ofstream out(filepath, std::ios::binary);
    if (!out) return;

    // Пишем магию и версию
    out.write(reinterpret_cast<const char*>(&SNAPSHOT_MAGIC), sizeof(SNAPSHOT_MAGIC));
    out.write(reinterpret_cast<const char*>(&SNAPSHOT_VERSION), sizeof(SNAPSHOT_VERSION));

    out.write(reinterpret_cast<const char*>(&tick), sizeof(tick));
    out.write(reinterpret_cast<const char*>(&width), sizeof(width));
    out.write(reinterpret_cast<const char*>(&height), sizeof(height));
    
    uint32_t next_id_val = next_animal_id.load();
    out.write(reinterpret_cast<const char*>(&next_id_val), sizeof(next_id_val));

    for (const auto& cell : *currentGrid) {
        out.write(reinterpret_cast<const char*>(&cell.animal), sizeof(Animal));
        out.write(reinterpret_cast<const char*>(&cell.plant_count), sizeof(uint8_t));
        out.write(reinterpret_cast<const char*>(&cell.plant_energy), sizeof(float));
        out.write(reinterpret_cast<const char*>(&cell.plant_genes), sizeof(Genes));
        out.write(reinterpret_cast<const char*>(&cell.fertility), sizeof(float));
        out.write(reinterpret_cast<const char*>(&cell.carrion), sizeof(float));
    }
    
    // Пишем сопутствующий json конфиг!
    config.saveToFile(filepath + ".json");
}

bool Simulation::loadSnapshot(const std::string& filepath) {
    // Сначала читаем сопутствующий json конфиг!
    if (!config.loadFromFile(filepath + ".json")) {
        return false;
    }

    std::ifstream in(filepath, std::ios::binary);
    if (!in) return false;

    // Проверяем магию и версию
    uint32_t r_magic = 0;
    uint32_t r_version = 0;
    in.read(reinterpret_cast<char*>(&r_magic), sizeof(r_magic));
    in.read(reinterpret_cast<char*>(&r_version), sizeof(r_version));

    if (r_magic != SNAPSHOT_MAGIC || r_version != SNAPSHOT_VERSION) {
        return false;
    }

    int r_tick, r_w, r_h;
    in.read(reinterpret_cast<char*>(&r_tick), sizeof(r_tick));
    in.read(reinterpret_cast<char*>(&r_w), sizeof(r_w));
    in.read(reinterpret_cast<char*>(&r_h), sizeof(r_h));
    
    uint32_t next_id_val = 1;
    in.read(reinterpret_cast<char*>(&next_id_val), sizeof(next_id_val));
    next_animal_id.store(next_id_val);
    dynasty_tracker.clear();

    if (r_w != width || r_h != height) {
        width = r_w;
        height = r_h;
        gridA.resize(width * height);
        gridB.resize(width * height);
        cellIndices.resize(width * height);
        std::iota(cellIndices.begin(), cellIndices.end(), 0);
    }

    tick = r_tick;
    for (auto& cell : *currentGrid) {
        in.read(reinterpret_cast<char*>(&cell.animal), sizeof(Animal));
        in.read(reinterpret_cast<char*>(&cell.plant_count), sizeof(uint8_t));
        in.read(reinterpret_cast<char*>(&cell.plant_energy), sizeof(float));
        in.read(reinterpret_cast<char*>(&cell.plant_genes), sizeof(Genes));
        in.read(reinterpret_cast<char*>(&cell.fertility), sizeof(float));
        in.read(reinterpret_cast<char*>(&cell.carrion), sizeof(float));
    }

    auto now = std::chrono::system_clock::now();
    auto in_time_t = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&in_time_t), "%Y%m%d_%H%M%S");
    session_id = ss.str() + "_continued";
    fs::create_directories(config.records_dir + "/" + session_id);

    return true;
}

std::map<std::string, GeneStats> Simulation::getGeneStatistics() const {
    std::vector<std::vector<float>> gene_values(static_cast<size_t>(GeneId::Count));
    std::vector<float> energies, ages;

    for (const auto& cell : *currentGrid) {
        if (cell.animal.alive) {
            for (size_t i = 0; i < static_cast<size_t>(GeneId::Count); ++i) {
                gene_values[i].push_back(cell.animal.genes[static_cast<GeneId>(i)]);
            }
            energies.push_back(cell.animal.energy);
            ages.push_back(static_cast<float>(cell.animal.age));
        }
    }

    auto calc = [](std::vector<float>& vec) -> GeneStats {
        if (vec.empty()) return { 0.0f, 0.0f, 0.0f };
        std::sort(vec.begin(), vec.end());
        return { vec.front(), vec.back(), vec[vec.size() / 2] };
    };

    std::map<std::string, GeneStats> stats;
    stats["01. Diet (0=H, 1=C)"] = calc(gene_values[static_cast<size_t>(GeneId::DietBias)]);
    stats["02. Size"]            = calc(gene_values[static_cast<size_t>(GeneId::Size)]);
    stats["03. Speed"]           = calc(gene_values[static_cast<size_t>(GeneId::Speed)]);
    stats["04. Power"]           = calc(gene_values[static_cast<size_t>(GeneId::Power)]);
    stats["05. Threshold"]       = calc(gene_values[static_cast<size_t>(GeneId::Threshold)]);
    stats["06. Mutability"]      = calc(gene_values[static_cast<size_t>(GeneId::Mutability)]);
    stats["07. Impulsivity"]     = calc(gene_values[static_cast<size_t>(GeneId::Impulsivity)]);
    stats["08. Sight"]           = calc(gene_values[static_cast<size_t>(GeneId::Sight)]);
    stats["09. Smell"]           = calc(gene_values[static_cast<size_t>(GeneId::Smell)]);
    stats["10. Social Bias"]     = calc(gene_values[static_cast<size_t>(GeneId::SocialBias)]);
    stats["11. Altruism"]        = calc(gene_values[static_cast<size_t>(GeneId::Altruism)]);
    stats["~ Energy"]           = calc(energies);
    stats["~ Age"]              = calc(ages);

    return stats;
}

void Simulation::restart(const std::string& configFile) {
    configPath = configFile;
    config.loadFromFile(configFile);

    width = config.grid_width;
    height = config.grid_height;

    // Пересоздаём буферы сетки и индексы под новый размер - Grid Width/Height
    // могли измениться (Apply and Restart из World Configuration Panel). Раньше
    // это никогда не срабатывало на практике только потому, что config.json был
    // невалидным JSON и grid_width/height из него не подгружались; теперь, когда
    // он читается по-настоящему, без ресайза здесь update()/addAnimals/addPlants
    // индексировали бы currentGrid/cellIndices за пределами их старого размера.
    gridA.resize(width * height);
    gridB.resize(width * height);
    cellIndices.resize(width * height);
    std::iota(cellIndices.begin(), cellIndices.end(), 0);

    int numAnimals = config.initial_animals;
    int numPlants = config.initial_plants;

    tick = 0;
    std::fill(currentGrid->begin(), currentGrid->end(), Cell());
    std::fill(nextGrid->begin(), nextGrid->end(), Cell());
    dynasty_tracker.clear();

    auto now = std::chrono::system_clock::now();
    auto in_time_t = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&in_time_t), "%Y%m%d_%H%M%S");
    session_id = ss.str();

    fs::create_directories(config.records_dir + "/" + session_id);
    
    // --- Сохраняем копию config.json в папку сессии! ---
    config.saveToFile(config.records_dir + "/" + session_id + "/config.json");

    addPlants(numPlants);
    addAnimals(numAnimals);
}

void Simulation::setTrackedPatriarch(uint32_t id, int x, int y) {
    if (id == 0) {
        dynasty_tracker.clear();
        for (auto& cell : *currentGrid) {
            cell.animal.is_tracked = false;
        }
        return;
    }

    dynasty_tracker.clear();
    
    // Рекурсивно находим всех существующих на карте потомков патриарха
    std::unordered_set<uint32_t> tracked_ids;
    tracked_ids.insert(id);
    
    bool added = true;
    while (added) {
        added = false;
        for (const auto& cell : *currentGrid) {
            if (cell.animal.alive) {
                if (tracked_ids.find(cell.animal.id) == tracked_ids.end()) {
                    if (cell.animal.parent_id != 0 && tracked_ids.find(cell.animal.parent_id) != tracked_ids.end()) {
                        tracked_ids.insert(cell.animal.id);
                        added = true;
                    }
                }
            }
        }
    }
    
    Animal patriarch;
    bool patriarch_found = false;
    for (int i = 0; i < (int)currentGrid->size(); ++i) {
        auto& cell = (*currentGrid)[i];
        if (cell.animal.alive) {
            if (tracked_ids.find(cell.animal.id) != tracked_ids.end()) {
                cell.animal.is_tracked = true;
                if (cell.animal.id == id) {
                    patriarch = cell.animal;
                    patriarch_found = true;
                    dynasty_tracker.setPatriarch(id, patriarch, tick, i % width, i / width);
                }
            } else {
                cell.animal.is_tracked = false;
            }
        } else {
            cell.animal.is_tracked = false;
        }
    }
    
    // Регистрируем обнаруженных потомков в истории
    if (patriarch_found) {
        for (int i = 0; i < (int)currentGrid->size(); ++i) {
            auto& cell = (*currentGrid)[i];
            if (cell.animal.alive && cell.animal.is_tracked && cell.animal.id != id) {
                dynasty_tracker.handleBirth(cell.animal, cell.animal.birth_tick, i % width, i / width);
            }
        }
    }
}

void Simulation::removeAnimals(int count) {
    std::mt19937 rng(std::random_device{}());
    std::vector<int> alive_indices;
    for (size_t i = 0; i < currentGrid->size(); ++i) {
        if ((*currentGrid)[i].animal.alive) alive_indices.push_back(i);
    }
    std::shuffle(alive_indices.begin(), alive_indices.end(), rng);
    int to_remove = std::min(count, (int)alive_indices.size());
    for (int i = 0; i < to_remove; ++i) {
        int idx = alive_indices[i];
        (*currentGrid)[idx].animal.alive = false;
        (*currentGrid)[idx].animal.death_reason = DeathReason::STARVATION;
        if ((*currentGrid)[idx].animal.is_tracked) {
            dynasty_tracker.handleDeath((*currentGrid)[idx].animal.id, DeathReason::STARVATION, idx % width, idx / width, 0.0f);
        }
    }
}

void Simulation::removePlants(int count) {
    std::mt19937 rng(std::random_device{}());
    std::vector<int> plant_cells;
    for (size_t i = 0; i < currentGrid->size(); ++i) {
        for (int p = 0; p < (*currentGrid)[i].plant_count; ++p) {
            plant_cells.push_back(i);
        }
    }
    std::shuffle(plant_cells.begin(), plant_cells.end(), rng);
    int to_remove = std::min(count, (int)plant_cells.size());
    for (int i = 0; i < to_remove; ++i) {
        int idx = plant_cells[i];
        if ((*currentGrid)[idx].plant_count > 0) {
            float E_avg = (*currentGrid)[idx].plant_energy / (*currentGrid)[idx].plant_count;
            (*currentGrid)[idx].plant_count--;
            (*currentGrid)[idx].plant_energy = std::max(0.0f, (*currentGrid)[idx].plant_energy - E_avg);
        }
    }
}
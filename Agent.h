#pragma once
#include <atomic>
#include <cstdint>
#include <vector>
#include <string>
#include <array>
#include <stdexcept>

enum class GeneId {
    Size = 0,
    Speed,
    Power,
    Threshold,
    Mutability,
    DietBias,
    Impulsivity,
    Sight,
    Smell,
    SocialBias,
    Altruism,
    Count
};

struct GeneDescriptor {
    GeneId id;
    std::string name;
    float min_val;
    float max_val;
    bool is_plant_applicable;
};

inline const std::vector<GeneDescriptor>& getGeneDescriptors() {
    static const std::vector<GeneDescriptor> descriptors = {
        { GeneId::Size,        "Size",        0.1f,  10.0f, true },
        { GeneId::Speed,       "Speed",       0.0f,  1.0f,  false },
        { GeneId::Power,       "Power",       0.1f,  2.0f,  true },
        { GeneId::Threshold,   "Threshold",   0.3f,  0.9f,  true },
        { GeneId::Mutability,  "Mutability",  0.05f, 0.5f,  true },
        { GeneId::DietBias,    "DietBias",    0.0f,  1.0f,  false },
        { GeneId::Impulsivity, "Impulsivity", 0.0f,  1.0f,  false },
        { GeneId::Sight,       "Sight",       0.0f,  1.0f,  false },
        { GeneId::Smell,       "Smell",       0.0f,  1.0f,  false },
        { GeneId::SocialBias,  "SocialBias", -1.0f,  1.0f,  false },
        { GeneId::Altruism,    "Altruism",    0.0f,  1.0f,  false }
    };
    return descriptors;
}

inline float getGeneMin(GeneId id) { return getGeneDescriptors()[static_cast<size_t>(id)].min_val; }
inline float getGeneMax(GeneId id) { return getGeneDescriptors()[static_cast<size_t>(id)].max_val; }

struct Genes {
    float size = 1.0f;
    float speed = 0.5f;
    float power = 1.0f;
    float threshold = 0.7f;
    float mutability = 0.1f;
    float dietBias = 0.5f; // 0 = травоядное, 1 = хищник
    float impulsivity = 0.2f;
    float sight = 0.5f;
    float smell = 0.5f;
    float socialBias = 0.0f;
    float altruism = 0.0f;

    float& operator[](GeneId id) {
        switch (id) {
            case GeneId::Size: return size;
            case GeneId::Speed: return speed;
            case GeneId::Power: return power;
            case GeneId::Threshold: return threshold;
            case GeneId::Mutability: return mutability;
            case GeneId::DietBias: return dietBias;
            case GeneId::Impulsivity: return impulsivity;
            case GeneId::Sight: return sight;
            case GeneId::Smell: return smell;
            case GeneId::SocialBias: return socialBias;
            case GeneId::Altruism: return altruism;
            default: throw std::out_of_range("Invalid GeneId");
        }
    }

    float operator[](GeneId id) const {
        switch (id) {
            case GeneId::Size: return size;
            case GeneId::Speed: return speed;
            case GeneId::Power: return power;
            case GeneId::Threshold: return threshold;
            case GeneId::Mutability: return mutability;
            case GeneId::DietBias: return dietBias;
            case GeneId::Impulsivity: return impulsivity;
            case GeneId::Sight: return sight;
            case GeneId::Smell: return smell;
            case GeneId::SocialBias: return socialBias;
            case GeneId::Altruism: return altruism;
            default: throw std::out_of_range("Invalid GeneId");
        }
    }
};

enum class DeathReason : uint8_t {
    ALIVE = 0,
    STARVATION,
    COMBAT,
    OLD_AGE
};

struct Animal {
    uint32_t id = 0;
    Genes genes;
    int age = 0;
    float energy = 10.0f;
    bool alive = false;
    bool is_tracked = false;
    int orig_idx = -1;
    uint8_t species_signature = 0;
    float actual_size = 0.1f;
    int maturation_age = 0;
    int max_age = 250;
    uint32_t parent_id = 0;
    int birth_tick = 0;
    DeathReason death_reason = DeathReason::ALIVE;

    bool isMature() const { return age >= maturation_age; }
};

struct Cell {
    Animal animal;
    
    uint8_t plant_count = 0;
    float plant_energy = 0.0f;
    Genes plant_genes;
    
    float fertility = 1.0f;
    float carrion = 0.0f;
    
    // Атомарный флаг нужен только для записи в NextGrid 
    // при конкуренции за ячейку (коллизии движения)
    std::atomic_flag lock = ATOMIC_FLAG_INIT;

    Cell() = default;
    Cell(const Cell& other) {
        animal = other.animal;
        plant_count = other.plant_count;
        plant_energy = other.plant_energy;
        plant_genes = other.plant_genes;
        fertility = other.fertility;
        carrion = other.carrion;
        // lock не копируется
    }
    Cell& operator=(const Cell& other) {
        if (this != &other) {
            animal = other.animal;
            plant_count = other.plant_count;
            plant_energy = other.plant_energy;
            plant_genes = other.plant_genes;
            fertility = other.fertility;
            carrion = other.carrion;
        }
        return *this;
    }
};
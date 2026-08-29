# Advanced Evolution Features Plan: Health, Energy & Non-Linear Combat Immunology

This plan outlines the next phase of premium biological features designed to elevate the simulation's depth, realism, and evolutionary game theory dynamics.

---

## Feature 1: The Health & Energy Separation (Physiological Realism)

Currently, an animal dies instantly when `energy <= 0`. We will split this into two decoupled physiological resources: **Energy** (fatigue/hunger) and **Health** (life points).

### 1. New Fields in `Animal`
* `float health = 100.0f;` — current life points.
* `float max_health = 100.0f;` — max life points, initialized as `actual_size * 100.0f` (juveniles start with ~20 HP, fully-grown giants have 100+ HP).

### 2. Metabolic Refactoring
* **Starvation (Голодание):** If `energy <= 0.0f`, instead of dying, the animal enters starvation. It takes health damage per tick:
  $$\text{health} \mathrel{-}= \text{starvation\_damage\_rate} \times \text{actual\_size}$$
* **Natural Healing (Регенерация):** If `energy > max_energy * 0.5f` (the stomach is full) and the animal is wounded, it slowly regenerates health by consuming extra energy:
  $$\text{health} \mathrel{+}= \text{regen\_rate}, \quad \text{energy} \mathrel{-}= \text{regen\_energy\_cost}$$
* **Senescence (Старение):** When `age >= max_age`, instead of instant death, the animal's physical health starts to decay:
  $$\text{health} \mathrel{-}= \text{old\_age\_damage\_rate}$$
* **Death Definition:** An animal is strictly considered dead only if `health <= 0.0f`.

---

## Feature 2: High-Dimensional Immunological Combat Bitmasks

Instead of simple physical attributes, combat is governed by a **32-bit Attack Mask** (`AttackMask`) and a **32-bit Defense Mask`** (`DefenseMask`) representing a complex, multi-dimensional co-evolutionary arms race.

### 1. The Matchup Advantage Formula
The advantage of attacker $F_1$ over defender $F_2$ is computed continuously using high-speed processor popcount instructions:
$$\text{Adv}(F_1, F_2) = \text{PopCount}(F_1.\text{AttackMask} \ \&\ \sim F_2.\text{DefenseMask})$$
This represents the number of attack vectors that the defender has no defensive antidotes for.

### 2. Solving the "All-Ones" Over-Specialization (Max-Out) Exploitation
To prevent the dominant evolutionary strategy from being "set all 64 bits to 1", we introduce two balancing constraints:

#### Constraint A: Thermodynamic/Metabolic Cost of Complexity
Every active bit in either `AttackMask` or `DefenseMask` increases the animal's base metabolic rate.
$$\text{ExtraMetabolism} = (\text{PopCount}(\text{AttackMask}) + \text{PopCount}(\text{DefenseMask})) \times \text{cost\_per\_bit}$$
*If an animal activates too many weapons/defenses, its energy consumption explodes, causing rapid starvation. This strictly forces specialization (e.g., maintaining only 3-5 high-value combat vectors).*

#### Constraint B: Situational Environmental Terrain Masks (Fuzzy Terrain)
On each tick, the simulation generates an environmental combat mask `EnvMask` representing active terrain advantages (e.g., fighting on trees, in water, in dense forest, or in darkness).
$$\text{Adv}(F_1, F_2) = \text{PopCount}((F_1.\text{AttackMask} \ \&\ \text{EnvMask}) \ \&\ \sim F_2.\text{DefenseMask})$$
*This introduces non-linearity. Certain weapons are disabled or amplified by current seasons or local plant density, meaning there is no single "perfect" bitmask.*

### 3. Diet Connection
* **Carnivores/Predators (`dietBias >= 0.5f`):** Have a higher mutation rate and lower metabolic cost for `AttackMask` bits.
* **Herbivores (`dietBias < 0.5f`):** Have a higher mutation rate and lower metabolic cost for `DefenseMask` bits (encouraging defensive shells, camouflage, and speed escapes).

---

## Feature 3: Visualization & GUI Enhancements

We will implement high-signal, professional visualizations for these new systems:

### 1. The 8-Axis Gene Octagram (Radar Chart)
Inside the `Selected Cell Info` window, the animal's 8 base genes (*Size, Speed, Power, Sight, Smell, Social, Altruism, Diet*) will be plotted on a gorgeous **8-Axis Radar Chart**:
* *Giant Herd Mammoths* will have shapes pulled towards Size, Power, Social, and Altruism.
* *Solitary Fast Carnivores* will have shapes pulled towards Speed, Power, Sight, and Smell.

```
       Size
        /\
  Smell/  \Speed
      |    |
 Sight|  * |Power
      \   /
  Social\/Altruism
       Diet
```

### 2. Offense vs. Defense Color Mapping
On the main map, animals will be colored using a highly intuitive linear color blend:
* 🟥 **Pure Red (Offense):** High `PopCount(AttackMask)` and low `PopCount(DefenseMask)` (Glass-Cannon Predators).
* 🟦 **Pure Blue (Defense):** High `PopCount(DefenseMask)` and low `PopCount(AttackMask)` (Armored Herbivores).
* 🟪 **Purple/Magenta (Balanced):** Equal parts Attack and Defense.
* ⬛ **Dark/Dull Gray (Primitive):** Very few active bits (low complexity, primitive prey).

### 3. Combat Profile Bars
Inside the selected cell panel, draw three small colored bars showing the exact `PopCount` of active attack bits, active defense bits, and the current environment alignment.

---

## Feature 4: Sensory Arms Race & Environmental Perception

Currently, `Sight` and `Smell` genes often decay to 0. In crowded ecosystems protected by herd sociality, the metabolic cost of maintaining these organs outweighs their benefits. Additionally, for performance and thread-safety (avoiding deep lock chains), true "long-range" vision across multiple grid cells is computationally prohibitive.

To make senses critical for survival within the **local neighborhood (adjacent cells)**, we will apply the same PopCount immunological bitmask logic to **pre-combat interaction (Detection and Camouflage)**, heavily modified by the local environment.

### 1. The Stealth vs. Detection Arms Race (Ключ-Замок для Органов Чувств)
We will introduce two new 16-bit masks to `Animal`: `CamoMask` (Camouflage/Stealth) and `DetectMask` (Perception/Vision).
* **Detection Rule (Local Cell Processing):** When an animal decides whether to attack a neighbor or run away, it must first "see" them. It cannot detect an opponent unless its `DetectMask` breaks the opponent's `CamoMask`.
  $$\text{Visibility}(A \to B) = \text{PopCount}(A.\text{DetectMask} \ \&\ \sim B.\text{CamoMask})$$
  *(If B has highly specialized camouflage bits and A lacks the matching detection bits, B is essentially invisible. A predator will walk past B without attacking, and prey will walk right into A's jaws without fleeing!)*

### 2. Environmental Sensory Filters (Влияние Среды на Маскировку)
Just like combat, sensory masks are dynamically filtered by the local terrain (`EnvMask`):
* **Sunlight (Day/Night Cycles):**
  * In darkness (night, winter), **visual** detection bits in the `DetectMask` are forcefully zeroed out (disabled). 
  * Only animals that mutated **olfactory (smell)** or thermal bits will be able to detect neighbors in the dark.
* **Plant Density & Size (Густая трава и Леса):**
  * **Tall Forests (`plant_size > 1.5f`):** Dense tree trunks scramble visual camouflage patterns. Visual `CamoMask` bits become less effective, but olfactory (smell) `DetectMask` bits are heavily amplified due to lingering scents in the stagnant forest air.
  * **Low Dense Grass (`plant_count > 100`):** Provides absolute physical cover for small animals (`actual_size < 0.5f`), artificially activating extra `CamoMask` bits and rendering them nearly immune to detection by giant predators.

### Evolutionary Impact
* This creates a continuous, high-stakes arms race for perception. If a herd evolves perfect "tall grass camouflage," local predators will starve until a mutant is born with "smell-based detection" bits.
* The ecosystem will split into distinct sensory niches: diurnal, visually reliant hunters in the open plains, and nocturnal, smell-reliant ambush predators in the dense forests.
* All of this occurs strictly within the high-performance local-cell lock radius, maintaining perfect 60+ TPS!

---

## Verification Plan
* Validate that `test_energy.cpp` compiles and all existing 7 test cases pass.
* Verify that metabolic costs prevent "All-Ones" exploit (animals with maxed-out bitmasks rapidly starve).
* Verify that table headers remain locked during vertical scrolling.

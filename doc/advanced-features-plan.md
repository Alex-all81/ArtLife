# Advanced Evolution Features Plan: Health, Energy, and Non-Linear Combat Immunology

This plan outlines the next phase of premium biological features designed to elevate the simulation's depth, realism, and evolutionary game theory dynamics.

---

## Feature 1: The Health & Energy Separation (Physiological Realism)

Currently, an animal dies instantly when `energy <= 0`. We will split this into two decoupled physiological resources: **Energy** (fatigue/hunger/stomach) and **Health** (life points).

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
On each tick, the simulation generates an environmental combat mask `EnvMask` representing active terrain advantages based on two physical factors:

1. **Sunlight/Seasons (Солнце):**
   * The seasonal/diurnal cycle (from $0$ to $2\pi$) is divided into 32 steps (slices).
   * At each step, a specific bit (or two adjacent bits) of the combat masks is deactivated (representing seasonal/diurnal affected skills, like frozen heat-sensors in winter or dried camo-glands in summer).
   $$\text{DeactivatedBit} = \text{static\_cast<int>}\left(\frac{\text{season\_phase}}{2\pi} \times 32.0\text{f}\right)$$

2. **Plant Genes/Vegetation (Растения):**
   The genes of plants in the battle cell (`plant_count`, `plant_genes.size`, and `plant_genes.power`) dynamically generate the local terrain mask `EnvMask`:
   * **Low Dense Grasslands (Густая низкая трава):** Activated when `plant_count > 100` and `size < 1.5f`. Deactivates large animal charge bits; activates defense/evasion bits for small animals (`actual_size < 0.5f`).
   * **Tall Canopy Forest (Высокие деревья/Лес):** Activated when `size >= 1.5f`. Deactivates high-speed charge/ramming attacks; activates stealth/ambush bits for animals with high Sight or Smell.
   * **Thorny Scrub (Колючий терновник):** Activated when `power >= 1.2f`. Soft-skinned animals (`low armor`) take passive damage per tick of fight; heavily boosts animals with high `Armor` bits.

### 3. Diet Connection
* **Carnivores/Predators (`dietBias >= 0.5f`):** Have a higher mutation rate and lower metabolic cost for `AttackMask` bits.
* **Herbivores (`dietBias < 0.5f`):** Have a higher mutation rate and lower metabolic cost for `DefenseMask` bits (encouraging defensive shells, camouflage, and speed escapes).

---

## Feature 3: Visualization & GUI Enhancements

We will implement high-signal, professional visualizations for these new systems:

### 1. The Global 8-Axis Gene Octagram (Global Radar Chart)
Inside the `Selected Cell Info` window, we will implement a highly requested **8-Axis Radar Chart** representing the fundamental physical/behavioral genes (*Size, Speed, Power, Sight, Smell, Social, Altruism, Diet*).

To make it a true masterpiece of information density, the chart will display **four nested polygons simultaneously**:
1. 🟥 **Max Polygon (Outer Outline):** Shows the maximum values of each gene currently alive in the entire world.
2. 🟩 **Median Polygon (Middle Shaded):** Shows the median values of each gene currently alive in the entire world.
3. 🟦 **Min Polygon (Inner Outline):** Shows the minimum values of each gene currently alive in the entire world.
4. 🟡 **Selected Animal Line (Thick colored line with dots):** Shows the actual genes of the currently selected animal.

*This allows the user to see the entire world's genetic distribution and the selected animal's place within it at a single glance, replacing a dozen statistics sub-windows.*

### 2. Offense vs. Defense Color Mapping (The Red-Blue Posture Spectrum)
On the main map, animals will be colored using a highly intuitive linear color blend indicating their combat posture:
* 🟥 **Pure Red (Offense):** High `PopCount(AttackMask)` and low `PopCount(DefenseMask)` (Glass-Cannon Predators).
* 🟦 **Pure Blue (Defense):** High `PopCount(DefenseMask)` and low `PopCount(AttackMask)` (Armored Herbivores).
* 🟪 **Purple/Magenta (Balanced):** Equal parts Attack and Defense.
* ⬛ **Dark/Dull Gray (Primitive):** Very few active bits (low complexity, primitive prey).

### 3. Combat Profile Bars
Inside the selected cell panel, draw three small colored bars showing the exact `PopCount` of active attack bits, active defense bits, and the current environment alignment.

---

## Verification Plan
* Validate that `test_energy.cpp` compiles and all existing 7 test cases pass.
* Verify that metabolic costs prevent "All-Ones" exploit (animals with maxed-out bitmasks rapidly starve).
* Verify that table headers remain locked during vertical scrolling.

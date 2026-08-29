# Advanced Evolution Features Plan: Health, Energy & Spectrally Segmented Senses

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

## Feature 2: 8-Bit Discrete Combat Weapon Masks

Combat utilizes highly readable **8-bit Attack and Defense Masks** representing discrete, named biological adaptations:
* **8 Attack bits (Weapons):** Claws, Fangs, Horns, Sting, Acid Glands, Electric Charge, Tail Strike, Trample.
* **8 Defense bits (Shields):** Carapace, Thick Hide, Camouflage, Spine Spikes, Bitter Toxicity, Agility/Dodge, Shell, Herd Shield.

### 1. The Matchup Advantage Formula
The advantage of attacker $F_1$ over defender $F_2$ is computed continuously using popcount:
$$\text{Adv}(F_1, F_2) = \text{PopCount}(F_1.\text{AttackMask} \ \&\ \sim F_2.\text{DefenseMask})$$

### 2. Solving the "All-Ones" Over-Specialization (Max-Out) Exploitation
To prevent the dominant evolutionary strategy from being "set all bits to 1", we introduce two balancing constraints:

#### Constraint A: Metabolic Cost of Active Weapons
Every active bit in either `AttackMask` or `DefenseMask` increases the animal's base metabolic rate.
$$\text{ExtraMetabolism} = (\text{PopCount}(\text{AttackMask}) + \text{PopCount}(\text{DefenseMask})) \times \text{cost\_per\_bit}$$
*If an animal activates too many biological weapons, its energy consumption explodes, causing rapid starvation, forcing strict tactical specialization (e.g., maintaining only 2-3 high-value weapons).*

#### Constraint B: Situational Environmental Terrain Masks (Fuzzy Terrain)
On each tick, the simulation generates an environmental combat mask `EnvMask` representing active terrain advantages (e.g., fighting in wetlands disables electric charge, while open spaces trample).
$$\text{Adv}(F_1, F_2) = \text{PopCount}((F_1.\text{AttackMask} \ \&\ \text{EnvMask}) \ \&\ \sim F_2.\text{DefenseMask})$$

---

## Feature 3: Sensory Spectrums & Continuous Camouflage Matching

To represent sensory organs realistically, **senses retain their continuous intensity (range)** but are paired with **continuous genetic wavelengths (spectrums)**, forcing a highly accurate, non-linear camouflage matching game.

### 1. New Continuous Genes
* `Sight_Wavelength` (continuous `0.0` to `1.0`) — represents the visual light spectrum the eyes are optimized to detect (e.g., infrared, visible, ultraviolet).
* `Camo_Wavelength` (continuous `0.0` to `1.0`) — represents the skin's actual camouflage pigment wavelength.
* `Smell_Chemical` (continuous `0.0` to `1.0`) — represents the chemical group the olfactory receptors are sensitive to (e.g., plant sap, meat/blood, pheromones).
* `Scent_Profile` (continuous `0.0` to `1.0`) — represents the animal's actual emitted chemical scent.

### 2. Trigonometric Cosine Spectral Matching (Нелинейное Согласование Волн)
Light and chemical signals behave like periodic physical waves. The color spectrum itself is a closed loop (red, green, blue, purple, and back to red). 

To represent this periodic non-linearity elegantly, genetic wavelengths are mapped to angles on the unit circle ($\theta \in [0, 2\pi]$) using sine and cosine. The **effective match factor** between attacker $A$ and prey $B$ is computed using the **cosine of their phase difference**:

$$\theta_A = A.\text{Sight\_Wavelength} \times 2\pi, \quad \theta_B = B.\text{Camo\_Wavelength} \times 2\pi$$
$$\text{MatchFactor} = 0.5\text{f} + 0.5\text{f} \times \cos(\theta_A - \theta_B)$$

We then calculate the continuous effective range of $A$'s senses:
$$\text{effective\_sight\_range} = \text{Sight} \times \text{MatchFactor}$$
$$\text{effective\_smell\_range} = \text{Smell} \times (0.5\text{f} + 0.5\text{f} \times \cos(\theta_{A,\text{smell}} - \theta_{B,\text{scent}}))$$

#### Why this is Mathematically & Biologically Superior:
* **Periodic Closed Wheel:** The visual spectrum is closed natively. Wavelengths of $0.0$ and $1.0$ represent the same hue (Magenta/Red), resolving naturally.
* **Fuzzy Bell-Curve Response:** Real biological photoreceptors (cones and rods) have a smooth, non-linear bell-curve response to wavelengths. The cosine matching formula acts as a perfect smooth bell-curve, eliminating sharp corners and offering highly realistic genetic adaptation thresholds.
  * **Perfect Match ($\theta_A = \theta_B$):** $\cos(0) = 1.0 \implies \text{MatchFactor} = 1.0$ (Full detection range).
  * **Perpendicular Mismatch ($\Delta\theta = \pi/2$):** $\cos(\pi/2) = 0.0 \implies \text{MatchFactor} = 0.5$ (Detection range halved).
  * **Opposite Counter ($\Delta\theta = \pi$):** $\cos(\pi) = -1.0 \implies \text{MatchFactor} = 0.0$ (Perfect camouflage, completely invisible).

### 3. Light & Vegetation Sensation Filters
* **Sunlight (Day/Night Cycles):**
  * In darkness (night, winter), **visual** sight is forcefully zeroed out: $\text{effective\_sight\_range} = 0$. 
  * Only animals that developed **olfactory (smell)** receptors can detect neighbors in the dark, creating a nocturnally dominated niche.
* **Plant Density & Size (Dense Grass and Forest):**
  * **Tall Forests (`plant_size > 1.5f`):** Scramble visual camouflage patterns, reducing `effective_sight_range` but **amplifying** olfactory `effective_smell_range` due to lingering scents in the stagnant forest air.
  * **Low Dense Grass (`plant_count > 100`):** Provides physical cover, artificially shifting the grass cell's background wavelength closer to $B$'s `Camo_Wavelength` and reducing predator sight detection.

---

## Feature 4: Visualization & GUI Enhancements

We will implement high-signal, professional visualizations for these new systems:

### 1. The Global 8-Axis Gene Octagram (Global Radar Chart)
Inside the `Selected Cell Info` window, we will implement an **8-Axis Radar Chart** representing the fundamental physical/behavioral genes (*Size, Speed, Power, Sight, Smell, Social, Altruism, Diet*).

To make it a true masterpiece of information density, the chart will display **four nested polygons simultaneously**:
1. 🟥 **Max Polygon (Outer Outline):** Shows the maximum values of each gene currently alive in the entire world.
2. 🟩 **Median Polygon (Middle Shaded):** Shows the median values of each gene currently alive in the entire world.
3. 🟦 **Min Polygon (Inner Outline):** Shows the minimum values of each gene currently alive in the entire world.
4. 🟡 **Selected Animal Line (Thick colored line with dots):** Shows the actual genes of the currently selected animal.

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

# Advanced Evolution Features Plan: Health, Senses, & Non-Linear Combat Physics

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

## Feature 2: 8-Bit Discrete Combat Weapon Masks & Weight-to-Skill Scaling

Combat utilizes highly readable **8-bit Attack and Defense Masks** representing discrete, named biological adaptations:
* **8 Attack bits (Weapons):** Claws, Fangs, Horns, Sting, Acid Glands, Electric Charge, Tail Strike, Trample.
* **8 Defense bits (Shields):** Carapace, Thick Hide, Camouflage, Spine Spikes, Bitter Toxicity, Agility/Dodge, Shell, Herd Shield.

### 1. Tactical Advantage Formula
The advantage of attacker $F_1$ over defender $F_2$ is computed continuously using popcount:
$$\text{Adv}(F_1, F_2) = \text{PopCount}(F_1.\text{AttackMask} \ \&\ \sim F_2.\text{DefenseMask})$$

### 2. Approved Design: Mass-Ratio Tactical Damping (Интеграция тактики и массы)
To prevent tiny venomous spiders from instantly killing giant elephants, the tactical advantage is scaled sublinearly by the physical size ratio of the combatants using a square-root damping factor:

$$\text{ScaleRatio} = \frac{\text{attacker.actual\_size}}{\text{defender.actual\_size}}$$
$$\text{TacticalBonus} = \text{Adv}(F_1, F_2) \times \sqrt{\text{ScaleRatio}}$$
$$\text{Damage} = \text{BaseDamage} \times \left(\frac{\text{attacker.genes.power}}{\text{defender.genes.power}}\right) \times (1.0\text{f} + \text{TacticalBonus} \times 3.0\text{f})$$

*The `3.0f` coefficient is a highly tunable game-design balance parameter, representing a maximum of **4x damage multiplier** for a perfect tactical weapon matchup of equal sizes.*

### 3. Future Upgrade: Algebraic Sigmoid Armor-Penetration (Сигмоида Пробития)
In subsequent milestones, we can model armor-piercing as a non-linear S-curve transition of quantity into quality using an ultra-fast algebraic sigmoid 4-й степени (without expensive `std::exp()` or `sqrt()` operations):
$$P(x) = \frac{x^4}{1.0\text{f} + x^4}, \quad \text{where} \ x = \frac{\text{Attacker\_Combat\_Power}}{\text{Defender\_Armor\_Threshold}}$$
* **Below threshold ($x < 0.7$):** $P(x) \approx 0.0$ (the skin blocks 100% of damage).
* **At threshold ($x = 1.0$):** $P(1.0) = 0.5$ (exactly 50% breakthrough).
* **Above threshold ($x > 1.8$):** $P(x) \approx 1.0$ (armor is completely penetrated/shatetered, 100% damage penetrates).

### 4. Solving the "All-Ones" Max-Out Exploitation
* **Metabolic Cost of Active Weapons:** Each active bit in `AttackMask` or `DefenseMask` increases the animal's base metabolic rate. Maxed-out animals will rapidly starve to death in 2 ticks, forcing strict tactical specialization (e.g. maintaining 2-3 high-value weapons).
* **Fuzzy Terrain environmental masks (`EnvMask`):** On each tick, the terrain generates a mask disabling or amplifying specific bits ( wetlands disable electric charge, etc.), meaning there is no "perfect" static bitmask.
* **Diet Connection:** Predators (`dietBias >= 0.5f`) get a metabolic discount and higher mutation chance for `AttackMask` bits; Herbivores (`dietBias < 0.5f`) get the same for `DefenseMask` bits.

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

* **Periodic Closed Wheel:** The visual spectrum is closed natively. Wavelengths of $0.0$ and $1.0$ represent the same hue (Magenta/Red), resolving naturally.
* **Fuzzy Bell-Curve Response:** Real biological photoreceptors (cones and rods) have a smooth, non-linear bell-curve response to wavelengths. The cosine matching formula acts as a perfect smooth bell-curve, eliminating sharp corners and offering highly realistic genetic adaptation thresholds.

### 3. Light & Vegetation Sensation Filters
* **Sunlight (Day/Night Cycles):**
  * In darkness (night, winter), **visual** sight is forcefully zeroed out: $\text{effective\_sight\_range} = 0$. 
  * Only animals that developed **olfactory (smell)** receptors can detect neighbors in the dark, creating a nocturnally dominated niche.
* **Plant Density & Size (Dense Grass and Forest):**
  * **Tall Forests (`plant_size > 1.5f`):** Scramble visual camouflage patterns, reducing `effective_sight_range` but **amplifying** olfactory `effective_smell_range` due to lingering scents in the stagnant forest air.
  * **Low Dense Grass (`plant_count > 100`):** Provides physical cover, artificially shifting the grass cell's background wavelength closer to $B$'s `Camo_Wavelength` and reducing predator sight detection.

---

## Feature 4: Genotype-Driven Irrationality & Sensation Signals (Fear & Rage Pendulum)

Currently, the behaviors of all animals are perfectly rational based on their diet. To watch natural selection sculpt rational behaviors out of chaotic genetic madness, we introduce **emotional/instinctual priority genes** that decouple the animal's cognitive choices from its actual digestive stomach.

### 1. The Fear & Rage Trigonometric Pendulum (Эмоциональный маятник)
We add a new continuous gene `aggression` (`0.0` to `1.0`) that acts as the baseline parameter for behavioral choices. On each tick, the animal calculates its current dynamic **Rage** and **Fear** hormones based on two real-time, normalized situational signals:

#### Signal A: Hunger (Голод)
$$\text{hunger} = 1.0\text{f} - \left( \frac{\text{energy}}{\text{max\_energy}} \right)$$
* *If the stomach is completely full, hunger is `0.0`. If starving, hunger is `1.0`, triggering desperation anger.*

#### Signal B: Local Danger (Опасность)
We scan the adjacent local neighborhood cells for any active threats (predators or enemies) and calculate their aggregate mass/power proximity weight:
$$\text{danger} = \sum_{\text{threats}} \frac{\text{threat.actual\_size} \times \text{threat.genes.power}}{\text{distance}^2}$$
*(Value is capped at 1.0f. If no predators are nearby, danger is `0.0`.)*

### 2. The Decision Choice (Вектор воли)
Using the `aggression` gene, we compute the two non-linear trigonometric hormones:
$$\text{Fear} = \sin\left(\text{danger} \times \frac{\pi}{2}\right) \times (1.0\text{f} - \text{genes.aggression})$$
$$\text{Rage} = \sin\left(\text{hunger} \times \frac{\pi}{2}\right) \times \text{genes.aggression}$$

* **Rage Mode ($\text{Rage} > \text{Fear}$):** The animal acts aggressively. It pursues food, ignores nearby enemies, and fights aggressively instead of running when cell collisions occur.
* **Fear Mode ($\text{Rage} \le \text{Fear}$):** The animal acts defensively. It panics, flees from predators, and yields cells rather than fighting.

*During evolution, some animals will be born with high aggression but low physical power (suicidal), while others will have zero aggression but massive sizes (cowardly giants). Natural selection will rapidly weed out irrational minds, leaving only those whose aggression levels perfectly match their actual physical attributes!*

---

## Feature 5: [Special Release / Future] The Genetic Turing-Tape Sequencer (ИИ-Дебаггер)

For advanced biological simulation, we can represent the animal's brain as a **circular genetic tape of 8 or 16 executable commands** (Sleep, Graze, Hunt, Flee, Wander, Socialize, Share). 

The animal's situational changes (Danger, Hunger, Seasons) act as **program pointer shifts** (e.g. hunger jumps pointer by $+2$, danger jumps by $+5$):
* **An irrational program** will jump from Hunger to "Sleep", causing starvation.
* **A rational program** will have compiled its instruction sequence so that hunger jumps lead to "Graze/Hunt", and danger jumps lead to "Flee".
* **GUI Debugger:** The UI will draw this tape as a running row of circular icons (fangs, shield, grass, zzz) with a real-time arrow indicator hopping across the instructions!

---

## Feature 6: Bergmann's Heat-Loss Law & Thermal Insulation (Борьба с карликовостью)

Currently, the ecosystem suffers from "pygmy trap" evolutionary selection: in times of scarcity (winter/seasons), small animals easily survive on tiny scraps of grass (energy cost is very low), while giants starve. To restore evolutionary balance and give large and very large animals their own crucial survival niche, we implement **Bergmann's Heat-Loss Law** based on surface-to-volume ratio ($S/V$).

### 1. Thermodynamic Cold Tax (Теплопотери на холоде)
Small bodies have massive surface areas relative to their volumes, causing them to lose heat almost instantly on cold ticks. Large bodies have high volume-to-surface-area ratios, providing a natural insulation (thermos-effect).
$$\text{HeatLossMult} = 1.0\text{f} + \frac{\text{ColdPenalty}}{\text{actual\_size}}$$
$$\text{metabolism} = \text{BaseMetabolism} \times \text{HeatLossMult}$$

* **During Winter (`ColdPenalty = 1.0`):**
  * **Tiny Mouse (`actual_size = 0.1`):** HeatLossMult = `1.0 + 10.0 = 11.0x`! Its metabolism explodes by 1100%, causing instant freezing and starvation in 1 tick unless it eats continuously.
  * **Giant Mammoth (`actual_size = 4.0`):** HeatLossMult = `1.0 + 0.25 = 1.25x`! Its metabolism barely increases by 25%. On its massive fat reserves, it easily survives 45+ ticks of deep winter without any food!

---

## Feature 7: Tall Vegetation Canopy Access Limits (Порог высоты растений)

During harsh winter seasons, low grass on the ground is covered by snow/frost and dies out (density falls to 0). Only tall, woody, hardy trees/canopies (`plant_genes.size >= 1.5f`) remain accessible.
* **Height Limit Rule:** An animal can only feed on plants if its physical size is high enough to reach the foliage:
  $$\text{can\_eat\_tall\_plant} = \text{actual\_size} \ge \text{plant\_genes.size} \times 0.3\text{f}$$
* **Evolutionary Impact:** Small animals are physically blocked from eating trees and will starve to death in winter, while giants easily graze on tall, evergreen canopies, creating an absolute survival monopoly for large body sizes.

---

## Feature 8: Migrational Range Locks (Миграционная ловушка мелких)

Under our new mass-scaled locomotion cost formula, moving a cell costs:
$$\text{MoveCost} = 0.5\text{f} + \text{speed} \times 0.2\text{f} + \text{actual\_size} \times \text{drag\_mult}$$
* **Tiny Mouse (`actual_size = 0.1`):** A single step costs `0.8` energy, which is 80% of its maximum capacity (`1.0`). If its local cell runs out of food, it is physically trapped; a single step to migrate will starve it.
* **Giant Mammoth (`actual_size = 4.0`):** A single step costs `11.0` energy, which is only 27% of its maximum capacity (`40.0`). It can easily migrate 3-4 cells across barren snow wastelands to find warm, fertile oases.

---

## Feature 9: Visualization & GUI Enhancements

We will implement high-signal, professional visualizations for these new systems:

### 1. The Global 8-Axis Gene Octagram (Global Radar Chart)
Inside the `Selected Cell Info` window, we will implement an **8-Axis Radar Chart** representing the fundamental physical/behavioral genes (*Size, Speed, Power, Sight, Smell, Social, Altruism, Diet*).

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

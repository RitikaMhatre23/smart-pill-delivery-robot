# 💊 Smart Pill Delivery Robot for Indoor Hospital Logistics

![Arduino](https://img.shields.io/badge/Arduino-Mega%202560-00979D?logo=arduino&logoColor=white)
![Raspberry Pi](https://img.shields.io/badge/Raspberry%20Pi-4-A22846?logo=raspberrypi&logoColor=white)
![ML](https://img.shields.io/badge/ML-SVM%20%7C%20Decision%20Tree-F7931E?logo=scikitlearn&logoColor=white)
![CAD](https://img.shields.io/badge/CAD-Fusion%20360-F58220?logo=autodesk&logoColor=white)
![Event](https://img.shields.io/badge/Seva%20Innovation%20Challenge-2026-purple)

**Engineering a Smart Pill Delivery Robot:** turning strict clinical constraints into a working differential-drive autonomous system.

The robot carries medicines from the nurse station to patient rooms. It follows a taped corridor line with a **PID-controlled 5-sensor IR array**, confirms each room with **RFID door tags**, and uses an **SVM classifier on the Raspberry Pi** to decide whether an obstacle is static (halt and alert) or a person walking by (pause and let them pass).

> B.Tech AI & Robotics, Semester 3 · Team of 3 · Budget ₹7,500 – ₹11,000 · Pitched at the **Seva Innovation Challenge 2026**

---

## 🎥 Prototype test drive

<p align="center">
  <img src="docs/images/pill_robot_demo.gif" width="280" alt="Pill delivery robot test drive" />
</p>
<p align="center"><i>The 3D-printed PLA/PETG chassis (split-chassis joints, internal tray lip) on its first differential-drive test run · <a href="docs/images/pill_robot_demo.mp4">full video</a></i></p>

---

## 🎯 The niche
Existing hospital robots usually do just one of these things: line following, RFID navigation or advanced obstacle logic. This project **combines traditional IR line following with SVM-based dynamic obstacle classification and RFID room verification**, all on a student budget.

## 🧭 Navigation logic: nurse station → patient room

```mermaid
flowchart LR
    A["<b>Step 1: Task initiation</b><br/>Nurse scans RFID tag<br/>→ queues Room ID + Medication ID"] --> B
    subgraph B["<b>Step 2: Corridor navigation loop</b>"]
        U["3 × HC-SR04<br/>ultrasonic"] --> S["SVM obstacle<br/>classifier (Pi 4)"]
        I["5-sensor IR<br/>line array"] --> P["Line-follow<br/>PID controller"]
    end
    B --> C["<b>Step 3: Endpoint match</b><br/>MFRC522 reads room-door tag<br/>→ stop, buzzer + LCD<br/>'Delivery for Room X'"]
```

## 🤖 ML: static vs dynamic obstacles
| | Static obstacle (trolley, wall) | Dynamic obstacle (person walking) |
|---|---|---|
| **Data pattern** | Constant ultrasonic distance + steady IR bounce | Ultrasonic distance that keeps changing over time |
| **Action** | Halt, buzzer alert, wait until cleared | Pause and hold position until the person passes |

Every 1-second window of front-sensor readings (20 samples at 20 Hz) is turned into six features: **mean, standard deviation, slope, range, mean absolute change and minimum**. A binary **SVM** (with a Decision Tree as a baseline) is trained on these patterns, with a target of **≥ 85 % accuracy** in telling the two states apart.

## 📐 Designing for clinical geometry
| Constraint | Design decision |
|---|---|
| 800 mm standard door clearance | Robot width capped at **≤ 400 mm**, leaving ≥ 200 mm safety margin per side |
| Tray-to-ceiling clearance | ≥ 2000 mm |
| IR floor clearance | **10–15 mm** for good tape reflectance |
| Ultrasonic sensors | Mounted **≥ 150 mm** high |
| RFID reader | Mounted **≤ 50 mm** from the door tags |

## 🏗️ Layered system integration
| Layer | Contents |
|---|---|
| **1: Payload / UI** | 350 mm high medication tray, LCD and RFID reader at nurse-friendly height |
| **2: Brain / Power** | Arduino Mega, Raspberry Pi 4 and 3S LiPo, kept low for a low centre of gravity |
| **3: Navigation deck** | 15 mm clearance floor IR array, 80 mm drive wheels, 50 mm caster |

### ⚖️ Mass budget and centre of gravity
Total unloaded mass **1298 g** (max **1800 g** with payload).

| Part | Share | Placement |
|---|---|---|
| Chassis frame | 31 % | Floor level, evenly spread |
| 3S LiPo battery | 16 % | Centre-low for stability |
| DC drive motors | 15 % | Low position |
| Payload | 12 % | Top-mounted medication tray |
| Processors | 7 % | Pi 4 + Arduino Mega mid-height |

## 🛠️ Iterative prototyping (my main contribution)
| Stage | Medium | Purpose |
|---|---|---|
| Conceptual geometry | Pencil & paper | Initial dimensions and differential-drive logic |
| Volumetric testing | Cardboard & hot glue | 1:1 footprint check and tray accessibility |
| Digital tolerance | **Fusion 360** | Interlocking joints and wall-thickness checks |
| Physical fabrication | **PLA / PETG** 3D printing | Final rigid chassis ready for hardware |

**Chassis features**
- **Split-chassis joints** let the large 60 × 40 cm body be printed in modular sections
- An **internal lip** holds the 300 × 200 mm medication tray securely
- **Recessed sensor ports** are built in for the front ultrasonic array

I also produced the **2D/3D engineering drawings** (first-angle orthographic + isometric) and ran the **static load stress simulation**.

## 🧰 Hardware
| Component | Qty | Purpose |
|---|---|---|
| Arduino Mega 2560 | 1 | Navigation + PID control |
| Raspberry Pi 4 | 1 | ML obstacle classification |
| IR line sensors (15 mm pitch) | 5 | Line-following array |
| HC-SR04 ultrasonic | 3 | Front, left and right obstacle sensing |
| MFRC522 RFID reader + tags | 1 + n | Nurse station and room-door verification |
| L298N motor driver | 1 | Differential drive |
| DC gear motors + 80 mm wheels | 2 | Drive |
| 50 mm caster | 1 | Support |
| 16×2 I2C LCD + buzzer + button | 1 each | Delivery status, alerts, confirmation |
| 3S LiPo battery | 1 | Power |

## 📁 Repository structure
```
smart-pill-delivery-robot/
├── firmware/pill_robot_mega/pill_robot_mega.ino   # PID line following, RFID, LCD, state machine
├── raspberry_pi/features.py                       # feature extraction
├── raspberry_pi/train_classifier.py               # trains SVM / Decision Tree
├── raspberry_pi/obstacle_bridge.py                # data logging + live classification
├── raspberry_pi/requirements.txt
├── docs/images/                                   # demo GIF + test-drive video
└── README.md
```

## 🚀 Getting started
1. **Arduino:** install the `MFRC522` and `LiquidCrystal_I2C` libraries, set your tag UIDs in `TAGS[]`, and flash `pill_robot_mega.ino`.
2. **Collect data** on the Pi (place static objects, then walk in front of the robot):
   ```bash
   cd raspberry_pi
   pip install -r requirements.txt
   python obstacle_bridge.py --log data.csv --label S   # static
   python obstacle_bridge.py --log data.csv --label D   # dynamic
   ```
3. **Train:** `python train_classifier.py data.csv`
4. **Run:** `python obstacle_bridge.py --model obstacle_model.joblib`. Then tap a room card at the nurse station, or add `--go 2` to send the robot to room 2.

## 📅 Milestones (12 weeks)
| Week | Milestone | Rubric weight |
|---|---|---|
| 2 | Chassis built | Hardware build quality: 15 % |
| 4 | PID line following on a 5 m corridor | |
| 6 | RFID identification working for 3 rooms | |
| 8 | SVM obstacle classifier deployed | ML performance: 25 % |
| 10 | Full delivery mission demo | System integration: 20 %, live demo: 15 % |
| 12 | Reliability test & report | Documentation: 10 %, design: 15 % |

## 🔮 Next-generation enhancements
- **Indoor GPS / UWB positioning:** move from fixed line following to free-roaming path planning
- **Multi-robot fleet management:** swarm logic with collision avoidance
- **HMIS integration:** connect to hospital databases for automatic scheduling
- **Temperature-controlled pill compartment** for sensitive medicines

> 🇮🇳 **Indian relevance:** smart hospital automation in line with the Ayushman Bharat digital health mission.

---
Made by **Ritika Mhatre** and team · B.Tech AI & Robotics, Atlas SkillTech University

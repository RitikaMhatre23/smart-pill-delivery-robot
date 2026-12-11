# 💊 Smart Pill Delivery Robot for Indoor Hospital Logistics

![Arduino](https://img.shields.io/badge/Arduino-Mega%202560-00979D?logo=arduino&logoColor=white)
![Raspberry Pi](https://img.shields.io/badge/Raspberry%20Pi-4-A22846?logo=raspberrypi&logoColor=white)
![ML](https://img.shields.io/badge/ML-SVM%20%7C%20Decision%20Tree-F7931E?logo=scikitlearn&logoColor=white)
![CAD](https://img.shields.io/badge/CAD-Fusion%20360-F58220?logo=autodesk&logoColor=white)
![Event](https://img.shields.io/badge/Seva%20Innovation%20Challenge-2026-purple)

An autonomous indoor robot that **delivers medicines to hospital wards**. It follows a line path, recognises each ward with **RFID tags**, and uses **machine learning to tell static obstacles from moving ones (people)**. That way it waits politely for people and only raises an alert for real blockages.

> B.Tech AI & Robotics, Semester 3 group project · Pitched at the **Seva Innovation Challenge 2026**

---

## ❗ Problem
Nurses spend a large part of each shift walking medicines between the pharmacy and wards. A low-cost delivery robot frees that time for patient care and cuts down on manual handling errors.

## ✨ Key features
- **Line following** with IR sensors on a fixed hospital route
- **RFID ward identification** (MFRC522): the robot stops only at the destination tag
- **ML obstacle classification** on the Raspberry Pi 4: an SVM / Decision Tree learns from ultrasonic distance patterns to tell a **static** obstacle (trolley, wall) from a **dynamic** one (person walking)
- **Context-aware behaviour:** it waits for moving obstacles and stops and raises an alert for static ones
- **Lockable medicine compartment** with a delivery confirmation button
- Custom **Fusion 360 chassis and enclosure**, 3D-printed

## 🏗️ System architecture

```mermaid
flowchart TB
    subgraph PI["Raspberry Pi 4"]
        ML["SVM / Decision Tree<br/>static vs dynamic classifier"]
    end
    subgraph MEGA["Arduino Mega 2560"]
        LF["IR line following"]
        US["HC-SR04 distance"]
        RF["MFRC522 RFID wards"]
        SM["State machine"]
    end
    US -- "D:&lt;cm&gt; @ 20 Hz" --> ML
    ML -- "C:S / C:D" --> SM
    LF --> SM
    RF --> SM
    SM --> DRV["L298N → 2 DC motors"]
    SM --> LATCH["Servo latch + buzzer"]
```

## 🔄 Robot state machine
| State | What happens |
|---|---|
| `IDLE` | Waits at the pharmacy for a ward number |
| `FOLLOW_LINE` | Follows the line and streams distance to the Pi |
| `OBSTACLE` | Stops and asks the Pi to classify the obstacle |
| `WAIT_DYNAMIC` | Person ahead: waits until the path clears |
| `BLOCKED` | Static obstacle: buzzer alert and waits for staff |
| `AT_WARD` | Destination RFID tag read: unlocks and waits for confirmation |
| `RETURN` | Returns to the pharmacy tag |

## 🤖 ML: static vs dynamic obstacles
Every 1-second window of ultrasonic readings (20 samples) is turned into six features: **mean, standard deviation, slope, range, mean absolute change and minimum distance**. A wall gives a flat signal, while a walking person gives a changing one with high variance. Both an **RBF-SVM** and a **Decision Tree** are trained, and the more accurate one is used on the robot.

## 🧰 Hardware (BOM)
| Component | Qty | Purpose |
|---|---|---|
| Arduino Mega 2560 | 1 | Real-time control |
| Raspberry Pi 4 | 1 | ML obstacle classification |
| MFRC522 RFID reader + tags | 1 + n | Ward identification |
| IR line sensors | 3 | Line following |
| HC-SR04 ultrasonic | 1 | Obstacle distance |
| L298N motor driver | 1 | Drive motors |
| DC geared motors + wheels | 2 | Differential drive |
| Caster wheel | 1 | Support |
| Push button, buzzer, servo latch | 1 each | Confirmation, alert, compartment lock |
| Battery pack + buck converter | 1 | Power |

## 📁 Repository structure
```
smart-pill-delivery-robot/
├── firmware/pill_robot_mega/pill_robot_mega.ino   # Arduino Mega control
├── raspberry_pi/features.py                       # feature extraction
├── raspberry_pi/train_classifier.py               # trains SVM / Decision Tree
├── raspberry_pi/obstacle_bridge.py                # data logging + live classification
├── raspberry_pi/requirements.txt
└── README.md
```

## 🚀 Getting started
1. **Arduino:** install the `MFRC522` library, set your tag UIDs in `WARD_TAGS[]`, and flash `pill_robot_mega.ino`.
2. **Collect data** on the Pi (place static objects, then walk in front of the robot):
   ```bash
   cd raspberry_pi
   pip install -r requirements.txt
   python obstacle_bridge.py --log data.csv --label S   # static
   python obstacle_bridge.py --log data.csv --label D   # dynamic
   ```
3. **Train:** `python train_classifier.py data.csv`
4. **Run and dispatch to ward 2:** `python obstacle_bridge.py --model obstacle_model.joblib --go 2`

## 🛠️ My role
**Mechanical design & CAD:** chassis and enclosure design in Fusion 360, 2D/3D drawings (first-angle orthographic + isometric), static load stress simulation, and 3D printing. I also worked on system integration with the team.

## 📅 Timeline (12 weeks)
Design & BOM → CAD & fabrication → electronics & line following → RFID navigation → ML data collection & training → integration → testing → demo & report.

## 🔮 Future work
- SLAM-based navigation without floor lines
- Lift/elevator integration for multi-floor delivery
- Nurse app for dispatch and delivery logs

---
Made by **Ritika Mhatre** and team · B.Tech AI & Robotics, Atlas SkillTech University

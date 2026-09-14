# Car OLED Storyboard

1.3" SH1106 128x64 driven by U8g2 (`Oled_1_3`). The header is always
`SELF-BALANCE BOT`, followed by `Mode : <name>`. The body depends on the
active mode. Redraws are throttled; the status text flows through a single
channel (`ModeManager::setStatusText`) so the status line never flickers.

> **Note:** The BLUETOOTH and 2WD1M dashboards are exactly the same layout —
> `Status`, `Speed`, and a third row — except that the third row shows the
> **steer** angle (2WD1M) instead of a pure **BT connection** text (BLUETOOTH).

## 1. Splash (startup)

```
+--------------------------------+
|      SELF-BALANCE BOT          |
|       Mode : BLUETOOTH         |
|                                |
|         Let's Go ...           |
+--------------------------------+
```

Shown ~200 ms at boot before the framed view is drawn.

## 2. BLUETOOTH view

```
+--------------------------------+
|      SELF-BALANCE BOT          |
|       Mode : BLUETOOTH         |
| Status : Forward               |
| Speed  : 170                   |
| BT Connected : YES   [|||]     |
+--------------------------------+
```

- `Status` scrolls if longer than the row width.
- Right edge shows 0..4 activity bars when connected (derived from `SPD=` in
  the extra info).

## 3. 2WD1M view

```
+--------------------------------+
|      SELF-BALANCE BOT          |
|        Mode : 2WD1M            |
| Status : Forward               |
| Speed  : 170                   |
| Steer : 90  BT:Y      [|||]    |
+--------------------------------+
```

- Identical to the BLUETOOTH view except the third body row shows the live
  servo angle (`Steer : <0..180>`, center 90) plus a compact connection
  indicator (`BT:Y` / `BT:N`).
- `Status` reflects the tank-style direction: `Forward`, `Backward`,
  `Left`, `Right` (from servo deviation), or `Stopped`.

## 4. AUTONOMOUS view

```
+--------------------------------+
|      SELF-BALANCE BOT          |
|        Mode : AUTONOMOUS       |
| Kp: 50.000       Ki: 0.800     |
| Kd: 3.500       OFF: +0.75°    |
|         Angle : +12.34°        |
| Speed: 170        OUT: 050%    |
+--------------------------------+
```

- Angle is inverted (highlighted); `OBSTACLE` / `FS` markers appear on the
  bottom row when active.
- In AUTO mode the status line is replaced by the live tilt angle (`+12.34`).

## 5. Other modes (placeholders)

```
+--------------------------------+
|      SELF-BALANCE BOT          |
|       Mode : PATH              |
|                                |
|        COMING SOON...          |
+--------------------------------+
```

## Boot behavior

- The car restores the last **mode** and **speed** on boot (Preferences
  namespace `botcfg`, keys `mode`/`spd`) and enters the same mode/speed it
  had before power-off.
- The remote restores its own copy of mode/speed, then re-syncs over
  Bluetooth (`REQ_STATE` -> `STATE;MODE=..;SPD=..`) as soon as it connects,
  so both sides always converge on the same state.

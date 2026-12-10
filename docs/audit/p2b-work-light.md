# P2b 修复间工作台灯复验

修复间 F 区工作台灯 LF 可被铃铛击碎。第一人称瞄准灯泡时出现菱形准星。铃铛命中后，灯泡裂开，原有灯束消失，G102 可沿用现有听觉逻辑调查落点。此处是可选的潜行机会。

## 同机位实拍

| 点亮 | 命中瞬间 | 碎灯后 |
|---|---|---|
| [before_work_light.png](../shots/P2b-work-light/before_work_light.png) | [detail_light_shatter.png](../shots/P2b-work-light/detail_light_shatter.png) | [after_work_light.png](../shots/P2b-work-light/after_work_light.png) |

三张图均由 M27b 读取 960×540 实际帧缓冲。相机在 `(X 35.25, N 30.60)`，朝向同一块灯泡。固定测试点的可见度从 **0.907** 降到 **0.000**，前后帧中有 **234,287 像素**达到暗化阈值。测试同时验证 CPU 与 GPU 的受光结果、旧读回失效、重进修复间保持熄灭，以及按 `R` 后恢复。

## 整关回放

| 候选 | 结果 |
|---|---|
| 内环、灯座造影、保留工作台灯 | 97.12 s 通关 |
| 内环、灯座造影、击碎工作台灯 | 88.15 s 通关 |
| 内环、箱子造影、击碎工作台灯、GPU 受光 | 87.67 s 通关，徒步 211.08 m，沿箱轨拖行 24 m |
| 击碎工作台灯并禁用造影 | 展厅被 G100 发现 |
| 击碎工作台灯并禁用拖箱 | 装卸廊被探头 201 发现 |

标准必经性搜索另有 4 条对照通关。分别禁用投铃、停机、造影、拖箱时，每项 95 条候选均在指定断面失败，共 380 条。单独禁用灯座或箱子时，其余造影解法各有 2 条回放通过。

破灯路线可以从工作台附近的屏风边探身投掷。上述成功回放介于 87.67–97.12 s，仍低于 M27b 的 100 s 目标下限，整关节奏待验收。

## 1080p 性能复测

三次均使用保留工作台灯的固定内环回放，耗时单位为 ms。

| 回放 | 整关 P95 | B/C P95 | D/F P95 |
|---|---:|---:|---:|
| 1 | 2.064 | 2.027 | 1.783 |
| 2 | 2.083 | 2.021 | 1.553 |
| 3 | 1.940 | 2.002 | 1.415 |

复测命令如下。

```powershell
cmake --build build --clean-first -j 6
ctest --test-dir build --output-on-failure
powershell -ExecutionPolicy Bypass -File tools/museum-audit.ps1 -Mode v2-play -Candidate inner:box:work-light:gpu -Output build/p2b-work-light
powershell -ExecutionPolicy Bypass -File tools/museum-audit.ps1 -Mode route -Route search -Level v2 -Output build/p2b-work-light-search
powershell -ExecutionPolicy Bypass -File tools/museum-audit.ps1 -Mode v2-play-benchmark -Output build/p2b-work-light-perf
```

## 作者试玩

1. 从 D4 进入修复间。在靠近工作台时按 `V` 切第一人称，抬头对准灯泡，等菱形准星出现后按 `Q`。确认碎裂、熄灯和守卫转向都清楚可见。
2. 碎灯后从工作台一旁通过，观察 G102 是否先走向声源。测试机位与 G102 的起始水平距离约 4.55 m，关灯后守卫视锥内且无遮挡时仍有约 2 m 的基础探测距离。
3. 按 `R` 重开，回到修复间确认灯重新点亮。再保持灯亮走一次，感受两种通过方式是否都有清楚的时机。

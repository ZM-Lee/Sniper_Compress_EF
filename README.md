# RMCC Sniper EF

纯 C++ 运行时的 EF-LIC 相机编码发送端。模型固定为 192x192、`force_ind=0`，每帧输出固定 1314 bit，按大端位序补齐为 165 Byte。

数据链路：

```text
Daheng Galaxy BGR frame
  -> OpenVINO fused BGR/RGB + resize + [-1, 1]
  -> EF-LIC force_ind=0 encoder
  -> 165-byte fixed bitstream
  -> one MQTT CustomByteBlock publish or one serial 0x0310 message
```

## 构建

依赖 C++17、CMake、OpenVINO Runtime、protobuf、libmosquitto；相机程序还需要 Daheng Galaxy SDK。

```bash
./scripts/build_sender.sh
```

产物：

```text
bin/librmcc_sniper_ef.so
bin/rmcc_sniper_ef_sender
bin/rmcc_sniper_ef_camera
```

checkpoint 已转换为固定尺寸 OpenVINO IR：

```text
models/eflic/eflic_encoder_192_force0.xml
models/eflic/eflic_encoder_192_force0.bin
```

## 验证

```bash
./scripts/check_env.sh
./scripts/run_dry_sender.sh 100
```

构建测试包含一条 165 Byte golden bitstream 对比，覆盖预处理、五组模型输出和位打包。

## 运行

MQTT 发送，每帧一次 publish：

```bash
./scripts/run_camera_sender.sh \
  --mqtt-host 127.0.0.1 \
  --mqtt-port 3333 \
  --mqtt-topic CustomByteBlock \
  --fps 50
```

串口发送：

```bash
./scripts/run_camera_sender.sh --serial-port /dev/ttyUSB0 --fps 50
```

默认配置位于 `config/sender.env`。OpenVINO 设备默认是 `GPU`；设备不可用时编码器会回退到 CPU。
默认先在相机硬件侧截取中心 1080x1080 ROI，再由 OpenVINO 使用双线性插值缩放到模型输入的 192x192。

## 码流格式

码流不带帧内 header，接收端必须按固定顺序读取：

| 字段 | 数量 | 位宽 |
|---|---:|---:|
| z | 9 | 10 |
| y0 | 36 | 10 |
| y1 | 36 | 9 |
| y2 | 36 | 8 |
| y3 | 36 | 7 |

合计 `1314 bit = 164.25 Byte`，最后 6 bit 补零，最终固定 165 Byte。字段和值内部均按 MSB-first 打包，与原 EF-LIC `numpy.packbits(..., bitorder="big")` 一致。

# 🌱 Smart Garden – Irigasi Otomatis dengan Node-RED

Prototipe sistem **Smart Garden** berbasis **Internet of Things (IoT) end-to-end** untuk memantau kelembaban tanah dan suhu udara secara real-time, serta mengendalikan **pompa air irigasi** dan **lampu grow light** secara otomatis maupun manual melalui dashboard **Node-RED**.

> Proyek Mini – Mata Kuliah **Pemrograman Internet of Things (SIF1502)**
> Program Studi Sistem Informasi, Fakultas Teknologi Informasi
> Universitas Islam Kalimantan Muhammad Arsyad Al Banjari Banjarbaru
> Dosen Pengampu: **Ahmadi, M.Kom**

---

## 📌 Latar Belakang

Penyiraman tanaman secara manual sering menyebabkan jadwal tidak teratur, tanaman kekurangan atau kelebihan air, dan pemborosan air. Pemantauan kelembaban tanah dan suhu juga sulit dijaga konsistensinya saat pengelola tidak berada di lokasi kebun. Sistem ini dibuat untuk mengatasi masalah tersebut dengan otomatisasi berbasis IoT.

## 🎯 Tujuan

1. Merancang arsitektur IoT end-to-end untuk pemantauan kelembaban tanah (%) dan suhu udara (°C) secara real-time.
2. Menerapkan otomatisasi irigasi berbasis **histeresis**: pompa **ON** saat kelembaban **< 40%** dan **OFF** saat **≥ 60%**.
3. Menyediakan saklar **kendali manual (override)** pompa air dan lampu grow light dari dashboard.
4. Menyusun alur komunikasi MQTT, diagram arsitektur, flowchart sistem, dan rencana pengujian terstruktur.

## ✨ Fitur Utama

- 📊 **Monitoring real-time** – gauge kelembaban tanah & suhu udara, serta grafik tren.
- 🤖 **Mode AUTO** – pompa dikendalikan otomatis dengan logika histeresis (mencegah relay *chattering*).
- 🕹️ **Mode MANUAL** – kontrol pompa dan lampu grow light lewat `ui_switch`.
- 🛡️ **Fail-safe** – pompa otomatis OFF setelah menyala maksimal **60 detik**.
- ⚠️ **Peringatan** – notifikasi di dashboard jika sensor gagal terbaca atau suhu **> 35°C**.
- 🔄 **Auto-reconnect** – perangkat dan Node-RED menyambung ulang saat Wi-Fi/broker terputus.
- 📡 **Status perangkat** – indikator `ONLINE` / `SENSOR_ERROR` / `OFFLINE` (via LWT).

---

## 🏗️ Arsitektur Sistem

Sistem mengikuti model tiga lapisan IoT: **Perception**, **Network**, dan **Application Layer**. Data sensor mengalir ke dashboard (uplink), sedangkan perintah kontrol mengalir dari dashboard ke aktuator (downlink) melalui broker MQTT.

| Lapisan | Fungsi | Komponen |
|---|---|---|
| **Perception** | Membaca parameter fisik & menggerakkan aktuator | Sensor kelembaban tanah, DHT22, relay 2 kanal, pompa air DC, lampu grow light, ESP32 (Wokwi) / Python 3 |
| **Network** | Mentransmisikan telemetri & perintah kontrol | Broker Eclipse Mosquitto (`localhost:1883`), QoS 1 & Retained |
| **Application** | Validasi data, logika kontrol, antarmuka | Node-RED flow (parsing, validasi, histeresis, fail-safe) & Node-RED Dashboard |

---

## 📡 Rancangan Topik MQTT

| Arah | Topik | Payload & Fungsi |
|---|---|---|
| Perangkat → Broker | `iot/kelompok2/sensor/kelembaban` | JSON `{"nilai": 35.2, "satuan": "%"}` – data kelembaban tiap 5 detik |
| Perangkat → Broker | `iot/kelompok2/sensor/suhu` | JSON `{"nilai": 29.4, "satuan": "C"}` – data suhu DHT22 tiap 5 detik |
| Node-RED → Broker | `iot/kelompok2/aktuator/pompa` | `ON` / `OFF` – perintah relay pompa air |
| Node-RED → Broker | `iot/kelompok2/aktuator/lampu` | `ON` / `OFF` – perintah relay lampu grow light |
| Perangkat → Broker | `iot/kelompok2/status/pompa` & `/lampu` | `ON` / `OFF` (retained) – umpan balik status aktuator |
| Perangkat → Broker | `iot/kelompok2/status/perangkat` | `ONLINE` / `SENSOR_ERROR` (LWT: `OFFLINE`) – kesehatan perangkat |

---

## 🧩 Daftar Komponen

### Perangkat Keras / Simulasi

| Komponen | Peran |
|---|---|
| ESP32 (Wokwi) / Python 3 | Unit pemroses utama: baca sensor, klien MQTT, kendali relay |
| Sensor Kelembaban Tanah | Mengukur kadar air media tanam (0–100%) |
| Sensor DHT22 | Mengukur suhu udara (°C) |
| Modul Relay 2 Kanal | Saklar terisolasi untuk pompa & lampu |
| Pompa Air DC | Menyiram tanaman (otomatis / manual) |
| LED Grow Light | Pencahayaan tambahan untuk fotosintesis |

### Perangkat Lunak

| Perangkat Lunak / Node | Fungsi |
|---|---|
| Eclipse Mosquitto | Broker MQTT lokal (`localhost:1883`) |
| Node-RED & Dashboard | Middleware alur data & antarmuka web (`/ui`) |
| `mqtt in` (3) / `mqtt out` (2) | Menerima data sensor/status & mengirim perintah aktuator |
| `function` (3) | Parsing JSON, validasi 0–100%, simpan mode AUTO/MANUAL, logika histeresis |
| `switch` / `trigger` | Rute status & fail-safe pompa 60 detik |
| `ui_gauge` (2) / `ui_chart` (1) | Indikator & grafik tren |
| `ui_switch` (3) / `ui_text` (2) | Saklar mode/pompa/lampu, status koneksi & peringatan |

---

## ⚙️ Logika Kontrol

```
Mode AUTO:
  kelembaban < 40%   → Pompa ON
  40% ≤ kelembaban < 60% → Pompa tetap pada status sebelumnya (zona penyangga / histeresis)
  kelembaban ≥ 60%   → Pompa OFF

Fail-safe : pompa otomatis OFF setelah ON selama 60 detik
Peringatan: suhu > 35°C atau sensor tidak valid → tampil di dashboard
Mode MANUAL: pompa & lampu dikendalikan langsung lewat ui_switch
```

---

## 🚀 Cara Menjalankan

### Prasyarat

- [Eclipse Mosquitto](https://mosquitto.org/) (broker lokal, port `1883`)
- [Node-RED](https://nodered.org/) + palet `node-red-dashboard`
- Akun [Wokwi](https://wokwi.com/) untuk simulasi ESP32 *(atau perangkat uji Python 3)*

### Langkah

1. **Jalankan broker Mosquitto**
   ```bash
   mosquitto -v
   ```
2. **Jalankan Node-RED** lalu pasang `node-red-dashboard` dari *Manage palette*.
   ```bash
   node-red
   ```
3. **Import flow** Node-RED (`flows/smart-garden-flow.json`) → *Deploy*.
4. **Jalankan simulasi perangkat** di Wokwi:
   👉 [https://wokwi.com/projects/482303532872118273](https://wokwi.com/projects/482303532872118273)
   Pastikan klien MQTT diarahkan ke broker yang dapat diakses dari simulator.
5. **Buka dashboard** di browser: `http://localhost:1880/ui`

> 💡 Skema topik MQTT dan flow Node-RED kompatibel untuk simulasi Wokwi ESP32 maupun perangkat uji Python tanpa mengubah arsitektur flow.

---

## 🧪 Rencana Pengujian

| No | Skenario | Hasil yang Diharapkan |
|---|---|---|
| 1 | Publish data sensor berkala | JSON terkirim tiap 5 detik, tampil di dashboard (< 2 detik) |
| 2 | Kelembaban < 40% (mis. 35%) mode AUTO | Perintah ON dikirim, pompa aktif |
| 3 | Kelembaban 45% lalu ≥ 60% (mis. 62%) | Pompa tetap ON di 45%; OFF saat ≥ 60% |
| 4 | Kontrol manual pompa & lampu | `ui_switch` mengubah relay sesuai perintah + umpan balik |
| 5 | Pompa menyala hingga 60 detik | Trigger fail-safe mengirim OFF |
| 6 | Suhu > 35°C (mis. 38°C) | Peringatan suhu tinggi pada `ui_text` |
| 7 | Broker terputus / data di luar 0–100% | Auto-reconnect; data korup ditolak, status `SENSOR_ERROR` |

---

## 📁 Struktur Repositori (disarankan)

```
smart-garden/
├── README.md
├── flows/
│   └── smart-garden-flow.json     # Export flow Node-RED
├── wokwi/                         # Kode ESP32 / simulasi
├── docs/
│   └── Laporan_Project_SmartGarden_Kelompok_2.pdf
└── LICENSE
```

---

## 🔮 Pengembangan Selanjutnya

- Mengintegrasikan perangkat keras ESP32, sensor, dan pompa nyata dengan skema topik MQTT dan flow yang sama.
- Menambahkan autentikasi broker (kredensial/TLS) dan basis data riwayat (MySQL/InfluxDB) untuk analisis kelembaban jangka panjang.

---

## 👥 Tim – Kelompok 2

1. Muhammad Khisbu Risky (2410020121) | KETUA
2. Siti Azizah Salsabila (2410020025)
3. Airin Nur Safrina (2410020129)
4. Meliya Dewi Yanti (2410020165)
5. Muhammad Nahwan Adh Hari (2410020162)

---

## 📄 Lisensi

Proyek ini dibuat untuk keperluan akademik. Tentukan lisensi yang sesuai (mis. MIT) dan tambahkan berkas `LICENSE` bila repositori dipublikasikan.

# NAPAS Kampus

**Sistem Pemetaan Kualitas Udara Mikrolingkungan Kampus Berbasis Crowdsourcing Real-Time**

Proyek Kelompok 9, FMIPA Universitas Gadjah Mada.

Stasiun pemantau udara resmi hanya mencakup wilayah kota secara luas, sehingga kondisi udara di titik-titik kampus sering tidak terpantau. NAPAS Kampus adalah sistem sederhana untuk mengukur dan mencatat kualitas udara di tiga titik FMIPA. Terdiri dari ESP32 dengan sensor, dan program C++ berbasis menu di laptop.

## Tim

| Nama                          | NIM                | Program Studi                 |
| ----------------------------- | ------------------ | ----------------------------- |
| Carlos Jeremia David Tambunan | 26/585472/PA/24611 | Ilmu Komputer                 |
| Faiz Luqmanul Hakim           | 26/586659/PA/24700 | Statistika                    |
| Farrel Timothy Budiyana       | 26/579146/PA/24268 | Elektronika dan Instrumentasi |
| Ibnu Royhan Firdausy          | 26/588386/PA/24804 | Ilmu Komputer                 |
| Siti Qomariah                 | 26/584611/PA/24529 | Ilmu Aktuaria                 |

## Isi Repositori

| File                   | Fungsi                                                      |
| ---------------------- | ----------------------------------------------------------- |
| `sketch_dec1a_ril.ino` | Program ESP32 (baca sensor, tampil di OLED, jawab perintah) |
| `C___NAPAS_KAMPUS.cpp` | Program laptop berbasis menu (C++)                          |
| `Napas_Kampus.pdf`     | Makalah proyek                                              |

## Video Demo

Video terlalu besar untuk diunggah ke repositori, jadi disimpan di Google Drive:

**[Tonton video demo](https://drive.google.com/drive/folders/1rPykBrMmDJnPkQOt_Hx8y8tdf-J33YMB?usp=sharing)**

## Perangkat Keras

| Komponen           | Fungsi              | Pin ESP32                    |
| ------------------ | ------------------- | ---------------------------- |
| ESP32              | Pengendali utama    | -                            |
| MQ-135             | Sensor gas          | GPIO 34                      |
| DHT11              | Suhu dan kelembapan | GPIO 15                      |
| OLED SSD1306 0,96" | Tampilan lokal      | SDA 21, SCL 22 (alamat 0x3C) |

Rangkaian disusun di breadboard dan ESP32 dihubungkan ke laptop dengan kabel USB.

## Cara Kerja

1. Laptop mengirim `GET_DATA` lewat kabel USB (serial, 115200 baud).
2. ESP32 menjawab `DATA:gas,suhu,lembab`, misalnya `DATA:1.35,29.5,62.0`.
3. Jawaban error: `ERROR:PEMANASAN` (MQ-135 belum siap), `ERROR:SENSOR` (gagal baca), `ERROR:PERINTAH` (perintah tidak dikenal).
4. Program laptop mengambil jam dari laptop, menghitung status, lalu menyimpan data (maksimal 100 catatan).

Indeks gas adalah **skala relatif** (pembacaan sekarang dibagi pembacaan udara bersih). Nilai ini **bukan ppm dan bukan PM2.5**.

## Klasifikasi Status

**Indeks gas**

| Indeks      | Status       |
| ----------- | ------------ |
| 0 – 1,2     | Baik         |
| > 1,2 – 1,5 | Sedang       |
| > 1,5 – 2,0 | Buruk        |
| > 2,0       | Sangat Buruk |

**Suhu dan kelembapan** (acuan Permenkes 1077/2011): suhu normal 18–30 °C, kelembapan normal 40–60 %.

**Status umum**: gas Buruk/Sangat Buruk menghasilkan **Buruk**. Gas Sedang, atau suhu/kelembapan di luar batas, menghasilkan **Perlu Perhatian**. Selain itu **Baik**.

## Menu Program Laptop

| Menu | Fungsi                                     | Konsep            |
| ---- | ------------------------------------------ | ----------------- |
| 1    | Request data dari ESP32 dan catat          | Serial USB        |
| 2    | Tampilkan riwayat                          | Perulangan        |
| 3    | Urutkan indeks gas (terendah ke tertinggi) | Bubble Sort       |
| 4    | Cari berdasarkan lokasi dan jam            | Sequential Search |
| 5    | Hitung rata-rata                           | Rekursi           |
| 6    | Hapus satu data                            | Array             |
| 7    | Keluar                                     | Do-while          |

**Lokasi pemantauan:** Gedung D FMIPA, Kantin BIOGEO, Parkiran Gedung D FMIPA.

## Cara Menjalankan

1. Upload `sketch_dec1a_ril.ino` ke ESP32 lewat Arduino IDE. Library yang dibutuhkan: Adafruit GFX, Adafruit SSD1306, DHT sensor library, dan Adafruit Unified Sensor.
2. Ganti `ADC_UDARA_BERSIH` (contoh bawaan: 700) dengan hasil kalibrasi sensor di udara bersih.
3. Tutup Serial Monitor Arduino IDE agar port tidak bentrok.
4. Kompilasi dan jalankan `C___NAPAS_KAMPUS.cpp` (kode menggunakan API port COM Windows).
5. Masukkan nama port ESP32 (contoh `COM5`), lalu pakai menu.

Catatan: setelah port dibuka, ESP32 restart (tunggu sekitar 3 detik). Sensor MQ-135 butuh pemanasan sekitar 3 menit sebelum data valid.

## Hasil Singkat

- Sembilan data uji nilai batas menghasilkan status yang sama dengan yang diharapkan. Batas atas bersifat inklusif (gas 1,20 masih Baik, 1,50 masih Sedang).
- Contoh pengukuran: Gedung D FMIPA gas 1,12 (Baik), Kantin BIOGEO 1,35 (Sedang), Parkiran 1,78 (Buruk). Titik terbersih adalah Gedung D FMIPA.
- Rata-rata tiga lokasi: gas 1,42 (Sedang), suhu 30,57 °C, kelembapan 58,33 %.

## Keterbatasan

- Laptop harus terhubung langsung ke ESP32 lewat kabel, sehingga jangkauan pengukuran terbatas.
- Indeks gas adalah skala internal kelompok dan batasnya perlu disesuaikan dengan kalibrasi.
- Data hanya tersimpan di memori selama program berjalan.

## Referensi

1. A. A. Rosa, B. A. Simon, dan K. S. Lieanto, "Sistem pendeteksi pencemar udara portabel menggunakan sensor MQ-7 dan MQ-135," _ULTIMA Computing_, vol. 12, no. 1, 2020.
2. R. Hidayati, "Sistem pemantauan kualitas udara secara real-time menggunakan ESP32 dan teknologi IoT," _Djtechno_, vol. 5, no. 2, 2024.
3. R. Muttaqin dkk., "Rancang bangun sistem pemantauan kualitas udara berbasis IoT dengan sensor DHT11 dan sensor MQ135," _Jurnal Pengelolaan Laboratorium Pendidikan_, vol. 6, no. 2, 2024.

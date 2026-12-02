#include <iostream>
#include <iomanip>
#include <string>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include <chrono>

#ifdef _WIN32
    #include <windows.h>
    typedef HANDLE PortSerial;
    PortSerial portH = INVALID_HANDLE_VALUE;
#endif

using namespace std;

const int BAUD_RATE = 115200;

const string DAFTAR_LOKASI[] = {
    "Gedung D FMIPA",
    "Kantin BIOGEO",
    "Parkiran Gedung D FMIPA"
};
const int JUMLAH_LOKASI = sizeof(DAFTAR_LOKASI) / sizeof(DAFTAR_LOKASI[0]);

const double SUHU_MIN   = 18.0;
const double SUHU_MAKS  = 30.0;
const double LEMBAB_MIN  = 40.0;
const double LEMBAB_MAKS = 60.0;

const double GAS_BATAS_BAIK   = 1.2;
const double GAS_BATAS_SEDANG = 1.5;
const double GAS_BATAS_BURUK  = 2.0;

struct DataUdara {
    string lokasi;
    int jam;
    int menit;
    double gas;
    double suhu;
    double lembab;
    string status;
};

const int MAX_DATA = 100;
DataUdara riwayat[MAX_DATA];
int jumlahData = 0;

int bacaInt(string pesan) {
    int angka;
    cout << pesan;
    while (!(cin >> angka)) {
        if (cin.eof()) {
            exit(0);
        }
        cin.clear();
        cin.ignore(1000, '\n');
        cout << "Harus angka ya, coba lagi: ";
    }
    cin.ignore(1000, '\n');
    return angka;
}

string bacaTeks(string pesan) {
    string teks;
    cout << pesan;
    getline(cin, teks);
    while (teks == "") {
        if (cin.eof()) {
            exit(0);
        }
        cout << "Gak boleh kosong ya, coba lagi: ";
        getline(cin, teks);
    }
    return teks;
}

void tunda(int ms) {
#ifdef _WIN32
    Sleep(ms);
#else
    usleep(ms * 1000);
#endif
}

long long waktuMs() {
    return chrono::duration_cast<chrono::milliseconds>(
        chrono::steady_clock::now().time_since_epoch()).count();
}

bool bukaPort(string nama, string &pesanError) {
#ifdef _WIN32
    string jalur = "\\\\.\\" + nama;
    portH = CreateFileA(jalur.c_str(), GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (portH == INVALID_HANDLE_VALUE) {
        pesanError = "Gagal buka " + nama + ". Cek nomor COM, dan tutup Serial Monitor Arduino IDE.";
        return false;
    }

    DCB dcb;
    memset(&dcb, 0, sizeof(dcb));
    dcb.DCBlength = sizeof(dcb);
    GetCommState(portH, &dcb);
    dcb.BaudRate = BAUD_RATE;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fDtrControl = DTR_CONTROL_DISABLE;
    dcb.fRtsControl = RTS_CONTROL_DISABLE;
    if (!SetCommState(portH, &dcb)) {
        pesanError = "Gagal ngatur port " + nama + ".";
        CloseHandle(portH);
        portH = INVALID_HANDLE_VALUE;
        return false;
    }

    COMMTIMEOUTS to;
    memset(&to, 0, sizeof(to));
    to.ReadTotalTimeoutConstant = 100;
    SetCommTimeouts(portH, &to);
    return true;
#else
    portH = open(nama.c_str(), O_RDWR | O_NOCTTY);
    if (portH < 0) {
        pesanError = "Gagal buka " + nama + ". Cek nama port (contoh /dev/ttyUSB0) dan izin aksesnya.";
        return false;
    }
    termios tio;
    tcgetattr(portH, &tio);
    cfmakeraw(&tio);
    cfsetispeed(&tio, B115200);
    cfsetospeed(&tio, B115200);
    tio.c_cflag |= (CLOCAL | CREAD);
    tio.c_cc[VMIN] = 0;
    tio.c_cc[VTIME] = 1;
    tcsetattr(portH, TCSANOW, &tio);
    return true;
#endif
}

void tutupPort() {
#ifdef _WIN32
    if (portH != INVALID_HANDLE_VALUE) CloseHandle(portH);
#else
    if (portH >= 0) close(portH);
#endif
}

void buangMasuk() {
#ifdef _WIN32
    PurgeComm(portH, PURGE_RXCLEAR);
#else
    tcflush(portH, TCIFLUSH);
#endif
}

bool tulisPort(string teks) {
#ifdef _WIN32
    DWORD terkirim = 0;
    return WriteFile(portH, teks.c_str(), (DWORD)teks.length(), &terkirim, NULL) && terkirim == teks.length();
#else
    return write(portH, teks.c_str(), teks.length()) == (ssize_t)teks.length();
#endif
}

bool bacaHuruf(char &huruf) {
#ifdef _WIN32
    DWORD terbaca = 0;
    if (!ReadFile(portH, &huruf, 1, &terbaca, NULL)) return false;
    return terbaca == 1;
#else
    return read(portH, &huruf, 1) == 1;
#endif
}

bool mintaData(double &gas, double &suhu, double &lembab, string &pesanError) {
    buangMasuk();

    if (!tulisPort("GET_DATA\n")) {
        pesanError = "Gagal ngirim request lewat USB.";
        return false;
    }

    string jawaban = "";
    string baris = "";
    bool ketemu = false;
    long long mulai = waktuMs();

    while (waktuMs() - mulai < 5000) {
        char huruf;
        if (!bacaHuruf(huruf)) continue;

        if (huruf == '\n') {
            if (baris.substr(0, 5) == "DATA:" || baris.substr(0, 6) == "ERROR:") {
                jawaban = baris;
                ketemu = true;
                break;
            }
            baris = "";
        } else if (huruf != '\r') {
            baris += huruf;
            if (baris.length() > 200) baris = "";
        }
    }

    if (!ketemu) {
        pesanError = "ESP32 gak ngejawab (timeout 5 detik). Kalo baru nyalain, tunggu sekitar 25 detik.";
        return false;
    }

    if (jawaban.substr(0, 5) != "DATA:") {
        if (jawaban == "ERROR:PEMANASAN") {
            pesanError = "Sensor gas MQ-135 masih pemanasan, tunggu sebentar.";
        } else if (jawaban == "ERROR:SENSOR") {
            pesanError = "Sensor gagal baca. Cek kabel DHT11 dan MQ-135.";
        } else {
            pesanError = "Jawaban ESP32: " + jawaban;
        }
        return false;
    }

    string isi = jawaban.substr(5);
    int koma1 = isi.find(',');
    int koma2 = isi.find(',', koma1 + 1);
    if (koma1 == -1 || koma2 == -1) {
        pesanError = "Format jawaban ESP32 salah: " + jawaban;
        return false;
    }

    gas = atof(isi.substr(0, koma1).c_str());
    suhu = atof(isi.substr(koma1 + 1, koma2 - koma1 - 1).c_str());
    lembab = atof(isi.substr(koma2 + 1).c_str());

    if (gas < 0 || lembab < 0 || lembab > 100) {
        pesanError = "Angka dari ESP32 gak valid.";
        return false;
    }

    return true;
}

void ambilWaktuSekarang(int &jam, int &menit) {
    time_t sekarang = time(NULL);
    tm *waktu = localtime(&sekarang);
    jam = waktu->tm_hour;
    menit = waktu->tm_min;
}

string tentukanStatusGas(double gas) {
    if (gas <= GAS_BATAS_BAIK) {
        return "Baik";
    } else if (gas <= GAS_BATAS_SEDANG) {
        return "Sedang";
    } else if (gas <= GAS_BATAS_BURUK) {
        return "Buruk";
    } else {
        return "Sangat Buruk";
    }
}

string tentukanStatusSuhu(double suhu) {
    if (suhu >= SUHU_MIN && suhu <= SUHU_MAKS) {
        return "Normal";
    } else {
        return "Di luar batas";
    }
}

string tentukanStatusLembab(double lembab) {
    if (lembab >= LEMBAB_MIN && lembab <= LEMBAB_MAKS) {
        return "Normal";
    } else {
        return "Di luar batas";
    }
}

string tentukanStatusUmum(double gas, double suhu, double lembab) {
    string statusGas = tentukanStatusGas(gas);

    if (statusGas == "Buruk" || statusGas == "Sangat Buruk") {
        return "Buruk";
    }

    if (statusGas == "Sedang" || tentukanStatusSuhu(suhu) != "Normal" || tentukanStatusLembab(lembab) != "Normal") {
        return "Perlu Perhatian";
    }

    return "Baik";
}

void cetakJam(int jam, int menit) {
    if (jam < 10) {
        cout << "0";
    }
    cout << jam << ":";
    if (menit < 10) {
        cout << "0";
    }
    cout << menit;
}

void cetakSatu(DataUdara d) {
    cout << "Lokasi      : " << d.lokasi << endl;
    cout << "Waktu       : ";
    cetakJam(d.jam, d.menit);
    cout << endl;
    cout << "Indeks gas  : " << d.gas << " (" << tentukanStatusGas(d.gas) << ")" << endl;
    cout << "Suhu        : " << d.suhu << " C (" << tentukanStatusSuhu(d.suhu) << ")" << endl;
    cout << "Kelembaban  : " << d.lembab << " % (" << tentukanStatusLembab(d.lembab) << ")" << endl;
    cout << "Status umum : " << d.status << endl;
}

int pilihLokasi() {
    cout << endl << "========== PILIH LOKASI ==========" << endl;
    for (int i = 0; i < JUMLAH_LOKASI; i++) {
        cout << i + 1 << ". " << DAFTAR_LOKASI[i] << endl;
    }

    int nomor = bacaInt("Pilih lokasi: ");

    if (nomor < 1 || nomor > JUMLAH_LOKASI) {
        cout << "Pilihan lokasi tidak valid." << endl;
        return -1;
    }

    return nomor - 1;
}

void tambahData() {
    if (jumlahData >= MAX_DATA) {
        cout << "Penyimpanan penuh, hapus data dulu." << endl;
        return;
    }

    int indeksLokasi = pilihLokasi();
    if (indeksLokasi == -1) {
        return;
    }

    cout << "Lokasi dipilih: " << DAFTAR_LOKASI[indeksLokasi] << endl;
    cout << "Kirim request ke ESP32 lewat USB..." << endl;

    double gas, suhu, lembab;
    string pesanError;

    if (!mintaData(gas, suhu, lembab, pesanError)) {
        cout << "Gagal: " << pesanError << endl;
        return;
    }

    int jam, menit;
    ambilWaktuSekarang(jam, menit);

    riwayat[jumlahData].lokasi = DAFTAR_LOKASI[indeksLokasi];
    riwayat[jumlahData].jam = jam;
    riwayat[jumlahData].menit = menit;
    riwayat[jumlahData].gas = gas;
    riwayat[jumlahData].suhu = suhu;
    riwayat[jumlahData].lembab = lembab;
    riwayat[jumlahData].status = tentukanStatusUmum(gas, suhu, lembab);

    cout << endl << "Data berhasil dicatat!" << endl;
    cetakSatu(riwayat[jumlahData]);

    jumlahData++;
}

void tampilkanSemuaData() {
    if (jumlahData == 0) {
        cout << "Belum ada data tersimpan." << endl;
        return;
    }

    cout << endl << "===== RIWAYAT KUALITAS UDARA =====" << endl;
    for (int i = 0; i < jumlahData; i++) {
        cout << endl << "Nomor data: " << i + 1 << endl;
        cetakSatu(riwayat[i]);
    }
    cout << "==================================" << endl;
}

void urutkanData() {
    if (jumlahData == 0) {
        cout << "Belum ada data untuk diurutkan." << endl;
        return;
    }

    DataUdara terurut[MAX_DATA];
    for (int i = 0; i < jumlahData; i++) {                          
        terurut[i] = riwayat[i];                                   
    }

    for (int i = 0; i < jumlahData - 1; i++) {
        for (int j = 0; j < jumlahData - i - 1; j++) {             
            if (terurut[j].gas > terurut[j + 1].gas) {             
                DataUdara sementara = terurut[j];                 
                terurut[j] = terurut[j + 1];                       
                terurut[j + 1] = sementara;                        
            }
        }
    }

    cout << endl << "===== PERINGKAT INDEKS GAS (TERENDAH -> TERTINGGI) =====" << endl;
    for (int i = 0; i < jumlahData; i++) {
        cout << endl << "Peringkat " << i + 1 << endl;
        cetakSatu(terurut[i]);
    }
    cout << "=======================================================" << endl;
}

void cariData() {
    if (jumlahData == 0) {
        cout << "Belum ada data untuk dicari." << endl;
        return;
    }

    int indeksLokasi = pilihLokasi();
    if (indeksLokasi == -1) {
        return;
    }

    int jamCari = bacaInt("Cari di jam berapa (0-23): ");
    if (jamCari < 0 || jamCari > 23) {
        cout << "Jam harus antara 0 sampai 23." << endl;
        return;
    }

    int jumlahDitemukan = 0;

    for (int i = 0; i < jumlahData; i++) {
        if (riwayat[i].lokasi == DAFTAR_LOKASI[indeksLokasi] && riwayat[i].jam == jamCari) {
            cout << endl << "Data ditemukan:" << endl;
            cout << "Nomor data  : " << i + 1 << endl;
            cetakSatu(riwayat[i]);
            jumlahDitemukan++;
        }
    }

    if (jumlahDitemukan == 0) {
        cout << "Belum ada pencatatan di lokasi dan jam tersebut." << endl;
    } else {
        cout << endl << "Jumlah catatan ditemukan: " << jumlahDitemukan << endl;
    }
}

double hitungTotalRekursif(int index, int filterLokasi, int jenis) {
    if (index >= jumlahData) {
        return 0;
    }

    double nilaiSekarang = 0;

    if (filterLokasi == -1 || riwayat[index].lokasi == DAFTAR_LOKASI[filterLokasi]) {
        if (jenis == 1) {
            nilaiSekarang = riwayat[index].gas;
        } else if (jenis == 2) {
            nilaiSekarang = riwayat[index].suhu;
        } else {
            nilaiSekarang = riwayat[index].lembab;
        }
    }

    return nilaiSekarang + hitungTotalRekursif(index + 1, filterLokasi, jenis);
}

void hitungRataRata() {
    if (jumlahData == 0) {
        cout << "Belum ada data untuk dihitung." << endl;
        return;
    }

    cout << endl << "===== PILIH DATA RATA-RATA =====" << endl;
    cout << "1. Semua lokasi" << endl;
    for (int i = 0; i < JUMLAH_LOKASI; i++) {
        cout << i + 2 << ". " << DAFTAR_LOKASI[i] << endl;
    }

    int pilihan = bacaInt("Pilih: ");

    if (pilihan < 1 || pilihan > JUMLAH_LOKASI + 1) {
        cout << "Pilihan tidak valid." << endl;
        return;
    }

    int filterLokasi = pilihan - 2;
    int banyakData = 0;

    for (int i = 0; i < jumlahData; i++) {
        if (filterLokasi == -1 || riwayat[i].lokasi == DAFTAR_LOKASI[filterLokasi]) {
            banyakData++;
        }
    }

    if (banyakData == 0) {
        cout << "Belum ada data untuk pilihan tersebut." << endl;
        return;
    }

    double rataGas = hitungTotalRekursif(0, filterLokasi, 1) / banyakData;
    double rataSuhu = hitungTotalRekursif(0, filterLokasi, 2) / banyakData;
    double rataLembab = hitungTotalRekursif(0, filterLokasi, 3) / banyakData;

    cout << endl << "===== HASIL RATA-RATA =====" << endl;
    if (filterLokasi == -1) {
        cout << "Lokasi      : Semua lokasi" << endl;
    } else {
        cout << "Lokasi      : " << DAFTAR_LOKASI[filterLokasi] << endl;
    }
    cout << "Jumlah data : " << banyakData << endl;
    cout << "Indeks gas  : " << rataGas << " (" << tentukanStatusGas(rataGas) << ")" << endl;
    cout << "Suhu        : " << rataSuhu << " C (" << tentukanStatusSuhu(rataSuhu) << ")" << endl;
    cout << "Kelembaban  : " << rataLembab << " % (" << tentukanStatusLembab(rataLembab) << ")" << endl;
}

void hapusData() {
    if (jumlahData == 0) {
        cout << "Belum ada data untuk dihapus." << endl;
        return;
    }

    tampilkanSemuaData();

    int nomor = bacaInt("Nomor data yang akan dihapus: ");

    if (nomor < 1 || nomor > jumlahData) {
        cout << "Nomor data tidak valid." << endl;
        return;
    }

    int indeks = nomor - 1;

    for (int i = indeks; i < jumlahData - 1; i++) {
        riwayat[i] = riwayat[i + 1];
    }

    jumlahData--;
    cout << "Satu catatan berhasil dihapus." << endl;
}

void tampilkanMenu() {
    cout << endl << "===== MONITORING KUALITAS UDARA =====" << endl;
    cout << "1. Request Data Sensor (dari ESP32)" << endl;
    cout << "2. Tampilkan Riwayat Data" << endl;
    cout << "3. Urutkan Indeks Gas (Terendah -> Tertinggi)" << endl;
    cout << "4. Cari Data (Lokasi + Jam)" << endl;
    cout << "5. Hitung Rata-rata" << endl;
    cout << "6. Hapus Satu Catatan Data" << endl;
    cout << "7. Keluar" << endl;
    cout << "=====================================" << endl;
}

int main() {
    cout << fixed << setprecision(2);

    cout << "===== PROGRAM LAPTOP: MONITORING KUALITAS UDARA (USB) =====" << endl;
    cout << "Sensor: MQ-135 (gas), DHT11 (suhu + kelembaban)" << endl;
    cout << "Catatan: indeks gas = skala relatif internal (bukan PM2.5 / ISPU)." << endl;
    cout << "Acuan suhu & kelembaban: Permenkes 1077/2011." << endl << endl;
    cout << "ESP32 dicolok lewat kabel USB. Tutup Serial Monitor Arduino IDE dulu." << endl;
    cout << "Nama port: lihat di Arduino IDE (Tools > Port), contoh COM5." << endl << endl;

    string namaPort = bacaTeks("Masukkan nama port ESP32 (contoh COM5): ");

    string pesanBuka;
    if (!bukaPort(namaPort, pesanBuka)) {
        cout << "Gagal: " << pesanBuka << endl;
        return 1;
    }

    cout << "Port " << namaPort << " terbuka. ESP32 restart sebentar, tunggu 3 detik..." << endl;
    cout << "(Setelah restart, sensor gas butuh pemanasan 3 menit.)" << endl;
    tunda(3000);
    buangMasuk();

    int pilihan;

    do {
        tampilkanMenu();
        pilihan = bacaInt("Pilih menu (1-7): ");

        switch (pilihan) {
            case 1:
                tambahData();
                break;
            case 2:
                tampilkanSemuaData();
                break;
            case 3:
                urutkanData();
                break;
            case 4:
                cariData();
                break;
            case 5:
                hitungRataRata();
                break;
            case 6:
                hapusData();
                break;
            case 7:
                cout << "Program selesai. Sampai jumpa!" << endl;
                break;
            default:
                cout << "Pilihan tidak valid. Masukkan angka 1-7." << endl;
        }
    } while (pilihan != 7);

    tutupPort();

    return 0;
}
import 'dart:convert';
import 'package:http/http.dart' as http;
import 'package:shared_preferences/shared_preferences.dart';

class ApiService {
  static String? espIp;

  // --------------------------------------------------
  // KAYITLI IP YÜKLE
  // --------------------------------------------------
  static Future<bool> loadSavedIp() async {
    final prefs = await SharedPreferences.getInstance();

    espIp = prefs.getString('esp_ip');

    if (espIp == null) return false;

    return await testConnection();
  }

  // --------------------------------------------------
  // IP KAYDET
  // --------------------------------------------------
  static Future<void> saveIp(String ip) async {
    final prefs = await SharedPreferences.getInstance();

    await prefs.setString('esp_ip', ip);

    espIp = ip;
  }

  // --------------------------------------------------
  // IP SİL
  // --------------------------------------------------
  static Future<void> clearIp() async {
    final prefs = await SharedPreferences.getInstance();

    await prefs.remove('esp_ip');

    espIp = null;
  }

  // --------------------------------------------------
  // OTOMATİK ESP BUL
  // --------------------------------------------------
  static Future<bool> discoverDevice() async {
    bool ok = await connectToDevice("192.168.4.1");

    if (ok) return true;

    for (int i = 1; i < 255; i++) {
      String ip = "192.168.1.$i";

      try {
        final response = await http
            .get(
              Uri.parse('http://$ip/info'),
            )
            .timeout(const Duration(milliseconds: 500));

        if (response.statusCode == 200 &&
            response.body.contains("Jaluzi")) {
          await saveIp(ip);
          return true;
        }
      } catch (_) {}
    }

    return false;
  }

  // --------------------------------------------------
  // BAĞLANTI TESTİ
  // --------------------------------------------------
  static Future<bool> testConnection() async {
    if (espIp == null) return false;

    try {
      final response = await http
          .get(
            Uri.parse('http://$espIp/status'),
          )
          .timeout(const Duration(seconds: 3));

      return response.statusCode == 200;
    } catch (_) {
      return false;
    }
  }

  // --------------------------------------------------
  // MANUEL BAĞLAN
  // --------------------------------------------------
  static Future<bool> connectToDevice(String ip) async {
    try {
      final response = await http
          .get(
            Uri.parse('http://$ip/status'),
          )
          .timeout(const Duration(seconds: 3));

      if (response.statusCode == 200) {
        await saveIp(ip);
        return true;
      }

      return false;
    } catch (_) {
      return false;
    }
  }

  // --------------------------------------------------
  // AÇ
  // --------------------------------------------------
  static Future<void> open() async {
    if (espIp == null) return;

    await http.get(
      Uri.parse('http://$espIp/open'),
    );
  }

  // --------------------------------------------------
  // KAPAT
  // --------------------------------------------------
  static Future<void> close() async {
    if (espIp == null) return;

    await http.get(
      Uri.parse('http://$espIp/close'),
    );
  }

  // --------------------------------------------------
  // DUR
  // --------------------------------------------------
  static Future<void> stop() async {
    if (espIp == null) return;

    await http.get(
      Uri.parse('http://$espIp/stop'),
    );
  }

  // --------------------------------------------------
  // KALİBRASYON
  // --------------------------------------------------
  static Future<void> calibrate() async {
    if (espIp == null) return;

    await http.get(
      Uri.parse('http://$espIp/calibrate'),
    );
  }

  // --------------------------------------------------
  // DURUM OKU
  // --------------------------------------------------
  static Future<String> getStatus() async {
    if (espIp == null) return "offline";

    try {
      final response = await http
          .get(
            Uri.parse('http://$espIp/status'),
          )
          .timeout(const Duration(seconds: 3));

      if (response.statusCode != 200) return "offline";

      final data = jsonDecode(response.body);

      return data["mode"] ?? "idle";
    } catch (_) {
      return "offline";
    }
  }

  // --------------------------------------------------
  // BATARYA OKU
  // --------------------------------------------------
  static Future<Map<String, dynamic>> getBattery() async {
    if (espIp == null) {
      return {
        "voltage": 0.0,
        "percent": 0,
      };
    }

    try {
      final response = await http
          .get(
            Uri.parse('http://$espIp/battery'),
          )
          .timeout(const Duration(seconds: 3));

      if (response.statusCode != 200) {
        return {
          "voltage": 0.0,
          "percent": 0,
        };
      }

      final data = jsonDecode(response.body);

      return {
        "voltage": (data["voltage"] ?? 0).toDouble(),
        "percent": data["percent"] ?? 0,
      };
    } catch (_) {
      return {
        "voltage": 0.0,
        "percent": 0,
      };
    }
  }

  // --------------------------------------------------
  // AYARLARI OKU
  // --------------------------------------------------
  static Future<Map<String, dynamic>> getConfig() async {
    if (espIp == null) return {};

    try {
      final response = await http
          .get(
            Uri.parse('http://$espIp/config'),
          )
          .timeout(const Duration(seconds: 3));

      if (response.statusCode != 200) return {};

      return jsonDecode(response.body);
    } catch (_) {
      return {};
    }
  }

  // --------------------------------------------------
  // AYARLARI KAYDET
  // --------------------------------------------------
  static Future<bool> saveConfig({
    required int openCmd,
    required int closeCmd,
    required int openTime,
    required int closeTime,
  }) async {
    if (espIp == null) return false;

    try {
      final response = await http.post(
        Uri.parse('http://$espIp/config'),
        headers: {
          'Content-Type': 'application/json',
        },
        body: jsonEncode({
          "open_cmd": openCmd,
          "close_cmd": closeCmd,
          "open_time": openTime,
          "close_time": closeTime,
        }),
      ).timeout(const Duration(seconds: 5));

      return response.statusCode == 200;
    } catch (_) {
      return false;
    }
  }

  // --------------------------------------------------
  // WIFI AYARLARINI KAYDET
  // --------------------------------------------------
  static Future<bool> saveWifi(
    String ssid,
    String password,
  ) async {
    if (espIp == null) return false;

    try {
      final response = await http.post(
        Uri.parse('http://$espIp/config'),
        headers: {
          'Content-Type': 'application/json',
        },
        body: jsonEncode({
          "ssid": ssid,
          "pass": password,
        }),
      ).timeout(const Duration(seconds: 5));

      return response.statusCode == 200;
    } catch (_) {
      return false;
    }
  }

  // --------------------------------------------------
  // FABRIKA AYARLARI
  // --------------------------------------------------
  static Future<bool> factoryReset() async {
    if (espIp == null) return false;

    try {
      final response = await http.post(
        Uri.parse(
          'http://$espIp/factoryreset',
        ),
      ).timeout(
        const Duration(seconds: 5),
      );

      return response.statusCode == 200;
    } catch (_) {
      return false;
    }
  }
}
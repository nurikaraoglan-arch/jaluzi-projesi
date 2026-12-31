import 'dart:async';

import 'package:flutter/material.dart';

import '../services/api_service.dart';
import 'scheduler_screen.dart';
import 'settings_screen.dart';
import 'onboarding_screen.dart';

class ControlScreen extends StatefulWidget {
  const ControlScreen({super.key});

  @override
  State<ControlScreen> createState() => _ControlScreenState();
}

class _ControlScreenState extends State<ControlScreen> {
  String status = "offline";

  double batteryVoltage = 0;
  int batteryPercent = 0;

  Timer? timer;

  @override
  void initState() {
    super.initState();

    refreshData();

    timer = Timer.periodic(
      const Duration(seconds: 2),
      (_) => refreshData(),
    );
  }

  Future<void> refreshData() async {
    await loadStatus();
    await loadBattery();
  }

  Future<void> loadStatus() async {
    String s = await ApiService.getStatus();

    if (!mounted) return;

    setState(() {
      status = s;
    });
  }

  Future<void> loadBattery() async {
    final battery = await ApiService.getBattery();

    if (!mounted) return;

    setState(() {
      batteryVoltage = battery["voltage"] ?? 0;
      batteryPercent = battery["percent"] ?? 0;
    });
  }


  Future<void> rediscoverDevice() async {
    ScaffoldMessenger.of(context).showSnackBar(
      const SnackBar(content: Text("Cihaz aranıyor...")),
    );

    bool ok = await ApiService.discoverDevice();

    if (!mounted) return;

    if (ok) {
      await refreshData();
      ScaffoldMessenger.of(context).showSnackBar(
        const SnackBar(content: Text("Cihaz bulundu")),
      );
    } else {
      ScaffoldMessenger.of(context).showSnackBar(
        const SnackBar(content: Text("Cihaz bulunamadı")),
      );
    }
  }

  Future<void> goToOnboarding() async {
    await ApiService.clearIp();

    if (!mounted) return;

    Navigator.pushAndRemoveUntil(
      context,
      MaterialPageRoute(
        builder: (_) => const OnboardingScreen(),
      ),
      (route) => false,
    );
  }


  @override
  void dispose() {
    timer?.cancel();
    super.dispose();
  }

  String statusText() {
    switch (status) {
      case "opening":
        return "Açılıyor";

      case "closing":
        return "Kapanıyor";

      case "calibrating":
        return "Kalibrasyon";

      case "idle":
        return "Beklemede";

      default:
        return "Bağlantı Yok";
    }
  }

  IconData batteryIcon() {
    if (batteryPercent > 80) return Icons.battery_full;
    if (batteryPercent > 60) return Icons.battery_6_bar;
    if (batteryPercent > 40) return Icons.battery_4_bar;
    if (batteryPercent > 20) return Icons.battery_2_bar;

    return Icons.battery_alert;
  }

  Color batteryColor() {
    if (batteryPercent > 80) return Colors.green;
    if (batteryPercent > 50) return Colors.lightGreen;
    if (batteryPercent > 30) return Colors.orange;

    return Colors.red;
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: const Text("Jaluzi Kontrol"),
      ),
      body: Padding(
        padding: const EdgeInsets.all(24),
        child: SingleChildScrollView(
          child: Column(
            children: [
              const SizedBox(height: 20),

              Card(
                child: Padding(
                  padding: const EdgeInsets.all(16),
                  child: Row(
                    children: [
                      Icon(
                        batteryIcon(),
                        size: 45,
                        color: batteryColor(),
                      ),

                      const SizedBox(width: 20),

                      Expanded(
                        child: Column(
                          crossAxisAlignment:
                              CrossAxisAlignment.start,
                          children: [
                            Text(
                              "$batteryPercent %",
                              style: TextStyle(
                                fontSize: 28,
                                fontWeight: FontWeight.bold,
                                color: batteryColor(),
                              ),
                            ),

                            Text(
                              "${batteryVoltage.toStringAsFixed(2)} V",
                              style: const TextStyle(
                                fontSize: 18,
                              ),
                            ),
                          ],
                        ),
                      ),
                    ],
                  ),
                ),
              ),

              const SizedBox(height: 20),

              const Icon(
                Icons.blinds,
                size: 90,
              ),

              const SizedBox(height: 20),

              Text(
                statusText(),
                style: const TextStyle(
                  fontSize: 24,
                  fontWeight: FontWeight.bold,
                ),
              ),

              if (status == "offline") ...[
                const SizedBox(height: 20),
                Card(
                  color: Colors.orange.shade100,
                  child: Padding(
                    padding: const EdgeInsets.all(16),
                    child: Column(
                      children: [
                        const Icon(Icons.wifi_off,
                            size: 50, color: Colors.orange),
                        const SizedBox(height: 10),
                        const Text(
                          "Cihaz bağlantısı kesildi",
                          style: TextStyle(
                            fontSize: 18,
                            fontWeight: FontWeight.bold,
                          ),
                        ),
                        const SizedBox(height: 10),
                        SizedBox(
                          width: double.infinity,
                          child: ElevatedButton(
                            onPressed: rediscoverDevice,
                            child: const Text("Cihazı Tekrar Ara"),
                          ),
                        ),
                        const SizedBox(height: 10),
                        SizedBox(
                          width: double.infinity,
                          child: OutlinedButton(
                            onPressed: goToOnboarding,
                            child: const Text("Kuruluma Dön"),
                          ),
                        ),
                      ],
                    ),
                  ),
                ),
              ],

              const SizedBox(height: 40),

              SizedBox(
                width: double.infinity,
                height: 60,
                child: ElevatedButton(
                  onPressed: () async {
                    await ApiService.open();
                  },
                  child: const Text(
                    "AÇ",
                    style: TextStyle(fontSize: 22),
                  ),
                ),
              ),

              const SizedBox(height: 15),

              SizedBox(
                width: double.infinity,
                height: 60,
                child: ElevatedButton(
                  onPressed: () async {
                    await ApiService.close();
                  },
                  child: const Text(
                    "KAPAT",
                    style: TextStyle(fontSize: 22),
                  ),
                ),
              ),

              const SizedBox(height: 15),

              SizedBox(
                width: double.infinity,
                height: 60,
                child: ElevatedButton(
                  onPressed: () async {
                    await ApiService.stop();
                  },
                  child: const Text(
                    "DUR",
                    style: TextStyle(fontSize: 22),
                  ),
                ),
              ),

              const SizedBox(height: 30),

              SizedBox(
                width: double.infinity,
                height: 55,
                child: OutlinedButton(
                  onPressed: () async {
                    await ApiService.calibrate();

                    if (!mounted) return;

                    ScaffoldMessenger.of(context).showSnackBar(
                      const SnackBar(
                        content: Text(
                          "Kalibrasyon başlatıldı",
                        ),
                      ),
                    );
                  },
                  child: const Text(
                    "Kalibrasyon Başlat",
                    style: TextStyle(fontSize: 18),
                  ),
                ),
              ),

              const SizedBox(height: 15),

              SizedBox(
                width: double.infinity,
                height: 55,
                child: ElevatedButton.icon(
                  icon: const Icon(Icons.schedule),
                  label: const Text(
                    "Zamanlayıcılar",
                    style: TextStyle(fontSize: 18),
                  ),
                  onPressed: () {
                    Navigator.push(
                      context,
                      MaterialPageRoute(
                        builder: (_) =>
                            const SchedulerScreen(),
                      ),
                    );
                  },
                ),
              ),

              const SizedBox(height: 15),

              SizedBox(
                width: double.infinity,
                height: 55,
                child: ElevatedButton.icon(
                  icon: const Icon(Icons.settings),
                  label: const Text(
                    "Ayarlar",
                    style: TextStyle(fontSize: 18),
                  ),
                  onPressed: () {
                    Navigator.push(
                      context,
                      MaterialPageRoute(
                        builder: (_) =>
                            const SettingsScreen(),
                      ),
                    );
                  },
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }
}
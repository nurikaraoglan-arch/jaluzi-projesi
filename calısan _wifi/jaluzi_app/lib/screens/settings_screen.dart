import 'package:flutter/material.dart';

import '../services/api_service.dart';
import 'onboarding_screen.dart';

class SettingsScreen extends StatefulWidget {
  const SettingsScreen({super.key});

  @override
  State<SettingsScreen> createState() => _SettingsScreenState();
}

class _SettingsScreenState extends State<SettingsScreen> {
  final openCmdController = TextEditingController();
  final closeCmdController = TextEditingController();

  final openTimeController = TextEditingController();
  final closeTimeController = TextEditingController();

  final wifiSsidController = TextEditingController();
  final wifiPassController = TextEditingController();

  bool loading = true;

  @override
  void initState() {
    super.initState();
    loadSettings();
  }

  Future<void> loadSettings() async {
    final config = await ApiService.getConfig();

    if (!mounted) return;

    openCmdController.text =
        (config["open_cmd"] ?? 80).toString();

    closeCmdController.text =
        (config["close_cmd"] ?? 95).toString();

    openTimeController.text =
        (config["open_time"] ?? 6000).toString();

    closeTimeController.text =
        (config["close_time"] ?? 6500).toString();

    setState(() {
      loading = false;
    });
  }

  Future<void> saveSettings() async {
    setState(() {
      loading = true;
    });

    bool result = await ApiService.saveConfig(
      openCmd: int.tryParse(openCmdController.text) ?? 80,
      closeCmd: int.tryParse(closeCmdController.text) ?? 95,
      openTime: int.tryParse(openTimeController.text) ?? 6000,
      closeTime: int.tryParse(closeTimeController.text) ?? 6500,
    );

    if (!mounted) return;

    setState(() {
      loading = false;
    });

    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(
        content: Text(
          result
              ? "Motor ayarları kaydedildi"
              : "Kaydetme başarısız",
        ),
      ),
    );
  }

  Future<void> saveWifiSettings() async {
    if (wifiSsidController.text.trim().isEmpty) {
      ScaffoldMessenger.of(context).showSnackBar(
        const SnackBar(
          content: Text("WiFi adı boş olamaz"),
        ),
      );
      return;
    }

    setState(() {
      loading = true;
    });

    bool result = await ApiService.saveWifi(
      wifiSsidController.text.trim(),
      wifiPassController.text.trim(),
    );

    if (!mounted) return;

    setState(() {
      loading = false;
    });

    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(
        content: Text(
          result
              ? "WiFi bilgileri gönderildi. Cihaz yeniden başlayacak."
              : "WiFi güncellenemedi",
        ),
      ),
    );
  }

  Future<void> factoryReset() async {
    bool? confirm = await showDialog<bool>(
      context: context,
      builder: (context) => AlertDialog(
        title: const Text("Fabrika Ayarları"),
        content: const Text(
          "Tüm ayarlar silinecek.\nDevam etmek istiyor musunuz?",
        ),
        actions: [
          TextButton(
            onPressed: () =>
                Navigator.pop(context, false),
            child: const Text("İptal"),
          ),
          ElevatedButton(
            onPressed: () =>
                Navigator.pop(context, true),
            child: const Text("Sıfırla"),
          ),
        ],
      ),
    );

    if (confirm != true) return;

    setState(() {
      loading = true;
    });

    bool result = await ApiService.factoryReset();

    if (result) {
      await ApiService.clearIp();

      if (!mounted) return;

      Navigator.pushAndRemoveUntil(
        context,
        MaterialPageRoute(
          builder: (_) => const OnboardingScreen(),
        ),
        (route) => false,
      );
      return;
    }

    if (!mounted) return;

    setState(() {
      loading = false;
    });

    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(
        content: Text(
          result
              ? "Cihaz sıfırlanıyor..."
              : "Sıfırlama başarısız",
        ),
      ),
    );
  }

  @override
  void dispose() {
    openCmdController.dispose();
    closeCmdController.dispose();
    openTimeController.dispose();
    closeTimeController.dispose();
    wifiSsidController.dispose();
    wifiPassController.dispose();
    super.dispose();
  }

  Widget buildField(
    String title,
    TextEditingController controller,
    String suffix,
  ) {
    return Padding(
      padding: const EdgeInsets.only(bottom: 16),
      child: TextField(
        controller: controller,
        keyboardType: TextInputType.number,
        decoration: InputDecoration(
          labelText: title,
          suffixText: suffix,
          border: const OutlineInputBorder(),
        ),
      ),
    );
  }

  Widget buildWifiField(
    String title,
    TextEditingController controller, {
    bool obscure = false,
  }) {
    return Padding(
      padding: const EdgeInsets.only(bottom: 16),
      child: TextField(
        controller: controller,
        obscureText: obscure,
        decoration: InputDecoration(
          labelText: title,
          border: const OutlineInputBorder(),
        ),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: const Text("Ayarlar"),
      ),
      body: loading
          ? const Center(
              child: CircularProgressIndicator(),
            )
          : Padding(
              padding: const EdgeInsets.all(20),
              child: SingleChildScrollView(
                child: Column(
                  children: [
                    const SizedBox(height: 10),

                    const Align(
                      alignment: Alignment.centerLeft,
                      child: Text(
                        "Motor Ayarları",
                        style: TextStyle(
                          fontSize: 22,
                          fontWeight: FontWeight.bold,
                        ),
                      ),
                    ),

                    const SizedBox(height: 20),

                    buildField(
                      "Açma Komutu",
                      openCmdController,
                      "",
                    ),

                    buildField(
                      "Kapama Komutu",
                      closeCmdController,
                      "",
                    ),

                    buildField(
                      "Açılma Süresi",
                      openTimeController,
                      "ms",
                    ),

                    buildField(
                      "Kapanma Süresi",
                      closeTimeController,
                      "ms",
                    ),

                    SizedBox(
                      width: double.infinity,
                      height: 55,
                      child: ElevatedButton(
                        onPressed: saveSettings,
                        child: const Text(
                          "Motor Ayarlarını Kaydet",
                          style: TextStyle(fontSize: 18),
                        ),
                      ),
                    ),

                    const SizedBox(height: 40),

                    const Divider(),

                    const SizedBox(height: 20),

                    const Align(
                      alignment: Alignment.centerLeft,
                      child: Text(
                        "WiFi Ayarları",
                        style: TextStyle(
                          fontSize: 22,
                          fontWeight: FontWeight.bold,
                        ),
                      ),
                    ),

                    const SizedBox(height: 20),

                    buildWifiField(
                      "Yeni WiFi SSID",
                      wifiSsidController,
                    ),

                    buildWifiField(
                      "Yeni WiFi Şifresi",
                      wifiPassController,
                      obscure: true,
                    ),

                    SizedBox(
                      width: double.infinity,
                      height: 55,
                      child: ElevatedButton.icon(
                        icon: const Icon(Icons.wifi),
                        label: const Text(
                          "WiFi Ayarlarını Güncelle",
                          style: TextStyle(fontSize: 18),
                        ),
                        onPressed: saveWifiSettings,
                      ),
                    ),

                    const SizedBox(height: 40),

                    const Divider(),

                    const SizedBox(height: 20),

                    SizedBox(
                      width: double.infinity,
                      height: 55,
                      child: ElevatedButton.icon(
                        icon: const Icon(Icons.restore),
                        style: ElevatedButton.styleFrom(
                          backgroundColor: Colors.red,
                        ),
                        label: const Text(
                          "Fabrika Ayarlarına Dön",
                          style: TextStyle(fontSize: 18),
                        ),
                        onPressed: factoryReset,
                      ),
                    ),

                    const SizedBox(height: 30),
                  ],
                ),
              ),
            ),
    );
  }
}
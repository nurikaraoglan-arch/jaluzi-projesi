import 'package:flutter/material.dart';
import 'package:http/http.dart' as http;

import 'device_search_screen.dart';

class WifiSetupScreen extends StatefulWidget {
  const WifiSetupScreen({super.key});

  @override
  State<WifiSetupScreen> createState() => _WifiSetupScreenState();
}

class _WifiSetupScreenState extends State<WifiSetupScreen> {
  final ssidController = TextEditingController();
  final passController = TextEditingController();

  bool saving = false;

  Future<void> saveWifi() async {
    if (ssidController.text.isEmpty) return;

    setState(() {
      saving = true;
    });

    try {
      final response = await http.post(
        Uri.parse("http://192.168.4.1/save"),
        body: {
          "ssid": ssidController.text.trim(),
          "pass": passController.text.trim(),
        },
      );

      if (!mounted) return;

      if (response.statusCode == 200) {
        Navigator.pushReplacement(
          context,
          MaterialPageRoute(
            builder: (_) => const DeviceSearchScreen(),
          ),
        );
      } else {
        setState(() {
          saving = false;
        });

        ScaffoldMessenger.of(context).showSnackBar(
          const SnackBar(
            content: Text(
              "WiFi bilgileri gönderilemedi",
            ),
          ),
        );
      }
    } catch (e) {
      setState(() {
        saving = false;
      });

      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(
          content: Text("Hata: $e"),
        ),
      );
    }
  }

  @override
  void dispose() {
    ssidController.dispose();
    passController.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: const Text("WiFi Kurulumu"),
        automaticallyImplyLeading: false,
      ),
      body: Padding(
        padding: const EdgeInsets.all(24),
        child: Column(
          children: [
            const SizedBox(height: 30),

            const Icon(
              Icons.router,
              size: 90,
            ),

            const SizedBox(height: 30),

            TextField(
              controller: ssidController,
              decoration: const InputDecoration(
                labelText: "Ev WiFi Adı (SSID)",
                border: OutlineInputBorder(),
              ),
            ),

            const SizedBox(height: 20),

            TextField(
              controller: passController,
              obscureText: true,
              decoration: const InputDecoration(
                labelText: "WiFi Şifresi",
                border: OutlineInputBorder(),
              ),
            ),

            const SizedBox(height: 30),

            SizedBox(
              width: double.infinity,
              height: 55,
              child: ElevatedButton(
                onPressed: saving ? null : saveWifi,
                child: saving
                    ? const CircularProgressIndicator()
                    : const Text(
                        "Kaydet",
                        style: TextStyle(fontSize: 18),
                      ),
              ),
            ),
          ],
        ),
      ),
    );
  }
}
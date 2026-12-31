import 'package:flutter/material.dart';

import '../services/api_service.dart';
import 'wifi_setup_screen.dart';
import 'control_screen.dart';

class DeviceSetupScreen extends StatefulWidget {
  const DeviceSetupScreen({super.key});

  @override
  State<DeviceSetupScreen> createState() => _DeviceSetupScreenState();
}

class _DeviceSetupScreenState extends State<DeviceSetupScreen> {
  bool connecting = false;

  Future<void> connectDevice() async {
    setState(() {
      connecting = true;
    });

    bool ok = await ApiService.discoverDevice();

    setState(() {
      connecting = false;
    });

    if (!mounted) return;

    if (ok) {
      // Eğer AP modundaysa WiFi kurulum ekranına git
      if (ApiService.espIp == "192.168.4.1") {
        Navigator.pushReplacement(
          context,
          MaterialPageRoute(
            builder: (_) => const WifiSetupScreen(),
          ),
        );
      }
      // Ev ağında bulunduysa direkt kontrol ekranına git
      else {
        Navigator.pushReplacement(
          context,
          MaterialPageRoute(
            builder: (_) => const ControlScreen(),
          ),
        );
      }
    } else {
      ScaffoldMessenger.of(context).showSnackBar(
        const SnackBar(
          content: Text("ESP bulunamadı"),
        ),
      );
    }
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: const Text("Cihaz Kurulumu"),
      ),
      body: Padding(
        padding: const EdgeInsets.all(24),
        child: Column(
          mainAxisAlignment: MainAxisAlignment.center,
          children: [
            const Icon(
              Icons.wifi,
              size: 100,
            ),

            const SizedBox(height: 30),

            const Text(
              "Telefonunuzu JALUZI-SETUP ağına bağlayın.\n\n"
              "Kurulum tamamlandıktan sonra uygulama cihazı otomatik bulacaktır.",
              textAlign: TextAlign.center,
              style: TextStyle(fontSize: 18),
            ),

            const SizedBox(height: 40),

            SizedBox(
              width: double.infinity,
              height: 55,
              child: ElevatedButton(
                onPressed: connecting ? null : connectDevice,
                child: connecting
                    ? const CircularProgressIndicator()
                    : const Text(
                        "Kuruluma Başla",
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
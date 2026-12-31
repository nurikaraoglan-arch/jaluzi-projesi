import 'dart:async';

import 'package:flutter/material.dart';

import '../services/api_service.dart';
import 'control_screen.dart';
import 'wifi_setup_screen.dart';

class DeviceSearchScreen extends StatefulWidget {
  const DeviceSearchScreen({super.key});

  @override
  State<DeviceSearchScreen> createState() =>
      _DeviceSearchScreenState();
}

class _DeviceSearchScreenState
    extends State<DeviceSearchScreen> {
  bool searching = true;
  bool found = false;

  String message =
      "Cihaz ev ağına bağlanıyor...\nLütfen bekleyin.";

  Timer? searchTimer;
  int elapsedSeconds = 0;

  @override
  void initState() {
    super.initState();

    startSearch();
  }

  Future<void> startSearch() async {
    setState(() {
      searching = true;
      message =
          "Cihaz ev ağına bağlanıyor...\nLütfen bekleyin.";
      elapsedSeconds = 0;
    });

    searchTimer?.cancel();

    searchTimer = Timer.periodic(
      const Duration(seconds: 5),
      (timer) async {
        elapsedSeconds += 5;

        bool ok = await ApiService.discoverDevice();

        if (!mounted) return;

        if (ok) {
          timer.cancel();

          setState(() {
            found = true;
            searching = false;
            message = "Cihaz bulundu.";
          });

          await Future.delayed(
            const Duration(seconds: 1),
          );

          if (!mounted) return;

          Navigator.pushAndRemoveUntil(
            context,
            MaterialPageRoute(
              builder: (_) => const ControlScreen(),
            ),
            (route) => false,
          );

          return;
        }

        if (elapsedSeconds >= 60) {
          timer.cancel();

          setState(() {
            searching = false;
            message =
                "Cihaz ağda bulunamadı.\nLütfen tekrar deneyin.";
          });
        }
      },
    );
  }

  @override
  void dispose() {
    searchTimer?.cancel();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: const Text("Cihaz Aranıyor"),
        automaticallyImplyLeading: false,
      ),
      body: Padding(
        padding: const EdgeInsets.all(24),
        child: Column(
          mainAxisAlignment:
              MainAxisAlignment.center,
          children: [
            const Icon(
              Icons.search,
              size: 90,
            ),

            const SizedBox(height: 30),

            searching
                ? const CircularProgressIndicator()
                : const Icon(
                    Icons.error_outline,
                    color: Colors.orange,
                    size: 60,
                  ),

            const SizedBox(height: 30),

            Text(
              message,
              textAlign: TextAlign.center,
              style: const TextStyle(
                fontSize: 18,
              ),
            ),

            const SizedBox(height: 40),

            if (!searching)
              SizedBox(
                width: double.infinity,
                height: 55,
                child: ElevatedButton(
                  onPressed: startSearch,
                  child: const Text(
                    "Tekrar Ara",
                    style: TextStyle(fontSize: 18),
                  ),
                ),
              ),

            const SizedBox(height: 15),

            if (!searching)
              SizedBox(
                width: double.infinity,
                height: 55,
                child: OutlinedButton(
                  onPressed: () {
                    Navigator.pushAndRemoveUntil(
                      context,
                      MaterialPageRoute(
                        builder: (_) =>
                            const WifiSetupScreen(),
                      ),
                      (route) => false,
                    );
                  },
                  child: const Text(
                    "Kuruluma Baştan Dön",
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
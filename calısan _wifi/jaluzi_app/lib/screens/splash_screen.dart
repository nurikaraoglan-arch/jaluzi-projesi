import 'package:flutter/material.dart';

import '../services/api_service.dart';
import 'control_screen.dart';
import 'onboarding_screen.dart';

class SplashScreen extends StatefulWidget {
  const SplashScreen({super.key});

  @override
  State<SplashScreen> createState() => _SplashScreenState();
}

class _SplashScreenState extends State<SplashScreen> {

  @override
  void initState() {
    super.initState();
    goNext();
  }

  Future<void> goNext() async {

    await Future.delayed(const Duration(seconds: 2));

    bool found = await ApiService.loadSavedIp();

    if (!mounted) return;

    if (found) {
      Navigator.pushReplacement(
        context,
        MaterialPageRoute(
          builder: (_) => const ControlScreen(),
        ),
      );
    } else {
      Navigator.pushReplacement(
        context,
        MaterialPageRoute(
          builder: (_) => const OnboardingScreen(),
        ),
      );
    }
  }

  @override
  Widget build(BuildContext context) {
    return const Scaffold(
      body: Center(
        child: Column(
          mainAxisAlignment: MainAxisAlignment.center,
          children: [

            Icon(
              Icons.blinds,
              size: 100,
            ),

            SizedBox(height: 20),

            Text(
              "Jaluzi Control",
              style: TextStyle(
                fontSize: 28,
                fontWeight: FontWeight.bold,
              ),
            ),

            SizedBox(height: 30),

            CircularProgressIndicator(),
          ],
        ),
      ),
    );
  }
}
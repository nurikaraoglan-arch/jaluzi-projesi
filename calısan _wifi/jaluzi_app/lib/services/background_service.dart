import 'dart:convert';

import 'package:shared_preferences/shared_preferences.dart';
import 'package:workmanager/workmanager.dart';

import 'api_service.dart';

const String taskName = "jaluziScheduler";

@pragma('vm:entry-point')
void callbackDispatcher() {
  Workmanager().executeTask((task, inputData) async {

    final prefs = await SharedPreferences.getInstance();

    final scheduleList =
        prefs.getStringList('schedules') ?? [];

    DateTime now = DateTime.now();

    for (String item in scheduleList) {

      final data = jsonDecode(item);

      int hour = data["hour"];
      int minute = data["minute"];
      String action = data["action"];

      if (now.hour == hour &&
          now.minute == minute) {

        String? ip = prefs.getString('esp_ip');

        if (ip != null) {

          ApiService.espIp = ip;

          if (action == "open") {
            await ApiService.open();
          }

          if (action == "close") {
            await ApiService.close();
          }
        }
      }
    }

    return Future.value(true);
  });
}

class BackgroundService {

  static Future<void> initialize() async {

    await Workmanager().initialize(
      callbackDispatcher,
      isInDebugMode: true,
    );

    await Workmanager().registerPeriodicTask(
      "jaluziTask",
      taskName,
      frequency: const Duration(minutes: 15),
    );
  }
}
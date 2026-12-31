import 'dart:convert';

import 'package:flutter/material.dart';
import 'package:intl/intl.dart';
import 'package:shared_preferences/shared_preferences.dart';

class SchedulerScreen extends StatefulWidget {
  const SchedulerScreen({super.key});

  @override
  State<SchedulerScreen> createState() => _SchedulerScreenState();
}

class _SchedulerScreenState extends State<SchedulerScreen> {
  List<Map<String, dynamic>> schedules = [];

  @override
  void initState() {
    super.initState();
    loadSchedules();
  }

  Future<void> loadSchedules() async {
    final prefs = await SharedPreferences.getInstance();

    final list = prefs.getStringList('schedules') ?? [];

    setState(() {
      schedules = list
          .map((e) => jsonDecode(e) as Map<String, dynamic>)
          .toList();
    });
  }

  Future<void> saveSchedules() async {
    final prefs = await SharedPreferences.getInstance();

    await prefs.setStringList(
      'schedules',
      schedules.map((e) => jsonEncode(e)).toList(),
    );
  }

  Future<void> addSchedule() async {
    TimeOfDay? picked = await showTimePicker(
      context: context,
      initialTime: TimeOfDay.now(),
    );

    if (picked == null) return;

    String? action = await showDialog<String>(
      context: context,
      builder: (context) {
        return AlertDialog(
          title: const Text("İşlem Seç"),
          content: Column(
            mainAxisSize: MainAxisSize.min,
            children: [
              ElevatedButton(
                onPressed: () => Navigator.pop(context, "open"),
                child: const Text("AÇ"),
              ),
              const SizedBox(height: 10),
              ElevatedButton(
                onPressed: () => Navigator.pop(context, "close"),
                child: const Text("KAPAT"),
              ),
            ],
          ),
        );
      },
    );

    if (action == null) return;

    schedules.add({
      "hour": picked.hour,
      "minute": picked.minute,
      "action": action,
    });

    schedules.sort((a, b) {
      int t1 = a["hour"] * 60 + a["minute"];
      int t2 = b["hour"] * 60 + b["minute"];
      return t1.compareTo(t2);
    });

    await saveSchedules();

    setState(() {});
  }

  Future<void> deleteSchedule(int index) async {
    schedules.removeAt(index);

    await saveSchedules();

    setState(() {});
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: const Text("Zamanlayıcılar"),
      ),
      floatingActionButton: FloatingActionButton(
        onPressed: addSchedule,
        child: const Icon(Icons.add),
      ),
      body: schedules.isEmpty
          ? const Center(
              child: Text(
                "Henüz zamanlayıcı yok",
                style: TextStyle(fontSize: 18),
              ),
            )
          : ListView.builder(
              itemCount: schedules.length,
              itemBuilder: (context, index) {
                final item = schedules[index];

                final dt = DateTime(
                  2025,
                  1,
                  1,
                  item["hour"],
                  item["minute"],
                );

                return Card(
                  margin: const EdgeInsets.all(8),
                  child: ListTile(
                    leading: const Icon(Icons.schedule),

                    title: Text(
                      DateFormat("HH:mm").format(dt),
                      style: const TextStyle(
                        fontSize: 24,
                        fontWeight: FontWeight.bold,
                      ),
                    ),

                    subtitle: Text(
                      item["action"] == "open"
                          ? "AÇ"
                          : "KAPAT",
                    ),

                    trailing: IconButton(
                      icon: const Icon(Icons.delete),
                      onPressed: () => deleteSchedule(index),
                    ),
                  ),
                );
              },
            ),
    );
  }
}
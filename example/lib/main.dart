import 'package:flutter_exit_plugin/flutter_exit_plugin.dart';
import 'package:flutter/material.dart';

void main() {
  runApp(const MyApp());
}

class MyApp extends StatelessWidget {
  const MyApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      home: Scaffold(
        appBar: AppBar(title: const Text('flutter_exit_plugin example')),
        body: Center(
          child: Column(
            mainAxisSize: MainAxisSize.min,
            children: [
              ElevatedButton(
                onPressed: () async {
                  await FlutterExitPlugin.exitApp();
                },
                child: const Text('退出'),
              ),
              const SizedBox(height: 12),
              ElevatedButton(
                onPressed: () async {
                  await FlutterExitPlugin.restartApp();
                },
                child: const Text('重启'),
              ),
            ],
          ),
        ),
      ),
    );
  }
}

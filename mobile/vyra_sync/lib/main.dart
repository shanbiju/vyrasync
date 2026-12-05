import 'package:flutter/material.dart';
import 'screens/calibration_screen.dart';
import 'screens/device_screen.dart';
import 'screens/music_screen.dart';
import 'screens/spatial_screen.dart';
import 'vyra_client.dart';

void main() => runApp(const VyraSyncApp());

class VyraSyncApp extends StatelessWidget {
  const VyraSyncApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'VYRA Sync',
      debugShowCheckedModeBanner: false,
      theme: ThemeData.dark().copyWith(
        scaffoldBackgroundColor: const Color(0xFF0B0B12),
        colorScheme: const ColorScheme.dark(
          primary: Color(0xFFA855F7),
          secondary: Color(0xFF22D3EE),
          surface: Color(0xFF131320),
        ),
      ),
      home: const VyraHomeShell(),
    );
  }
}

class VyraHomeShell extends StatefulWidget {
  const VyraHomeShell({super.key});

  @override
  State<VyraHomeShell> createState() => _VyraHomeShellState();
}

class _VyraHomeShellState extends State<VyraHomeShell> {
  final VyraClient client = VyraClient();
  int tabIndex = 0;

  @override
  void initState() {
    super.initState();
    client.addListener(() {
      if (mounted) setState(() {});
    });
    client.connect();
  }

  @override
  void dispose() {
    client.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final screens = [
      MusicScreen(client: client),
      SpatialScreen(client: client),
      CalibrationScreen(client: client),
      DeviceScreen(client: client),
    ];

    return Scaffold(
      appBar: AppBar(
        backgroundColor: const Color(0xFF131320),
        title: const Text(
          'VYRA SYNC',
          style: TextStyle(color: Color(0xFF22D3EE), letterSpacing: 2, fontWeight: FontWeight.bold),
        ),
        actions: [
          Switch(
            value: client.power,
            activeColor: const Color(0xFFA855F7),
            onChanged: (v) {
              client.power = v;
              client.send({'type': 'set_power', 'on': v});
              setState(() {});
            },
          ),
        ],
      ),
      body: screens[tabIndex],
      bottomNavigationBar: NavigationBar(
        backgroundColor: const Color(0xFF131320),
        indicatorColor: const Color(0xFFA855F7).withOpacity(0.28),
        selectedIndex: tabIndex,
        onDestinationSelected: (i) => setState(() => tabIndex = i),
        destinations: const [
          NavigationDestination(icon: Icon(Icons.graphic_eq), label: 'Music'),
          NavigationDestination(icon: Icon(Icons.spatial_audio_off), label: 'Spatial'),
          NavigationDestination(icon: Icon(Icons.straighten), label: 'Calibrate'),
          NavigationDestination(icon: Icon(Icons.memory), label: 'Device'),
        ],
      ),
    );
  }
}

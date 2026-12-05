import 'package:flutter/material.dart';
import '../vyra_client.dart';

class DeviceScreen extends StatefulWidget {
  final VyraClient client;
  const DeviceScreen({super.key, required this.client});

  @override
  State<DeviceScreen> createState() => _DeviceScreenState();
}

class _DeviceScreenState extends State<DeviceScreen> {
  late final TextEditingController hostCtrl;

  @override
  void initState() {
    super.initState();
    hostCtrl = TextEditingController(text: widget.client.host);
  }

  @override
  void dispose() {
    hostCtrl.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final d = widget.client.deviceInfo;
    return ListView(
      padding: const EdgeInsets.all(14),
      children: [
        _card('Controller Connection', [
          TextField(
            controller: hostCtrl,
            decoration: const InputDecoration(labelText: 'ESP32 IP (VYRA-Setup: 192.168.4.1)'),
          ),
          const SizedBox(height: 10),
          Row(children: [
            ElevatedButton(
              onPressed: () => widget.client.connect(hostCtrl.text),
              child: Text(widget.client.connected ? 'Reconnect' : 'Connect'),
            ),
            const SizedBox(width: 10),
            Text(widget.client.connected ? 'Status: Connected' : 'Status: Offline', style: TextStyle(color: widget.client.connected ? const Color(0xFF22D3EE) : const Color(0xFF94A3B8))),
          ]),
        ]),
        _card('ESP32 Hardware Diagnostics', [
          Text('Product: ${d['product'] ?? 'VYRA Core'}'),
          Text('Firmware: ${d['version'] ?? '0.1'}'),
          Text('Chip: ${d['chip'] ?? 'ESP32'}'),
          Text('Flash: ${((d['flash_bytes'] as num? ?? 0) / (1024 * 1024)).toStringAsFixed(0)} MB'),
          Text('PSRAM: ${((d['psram_bytes'] as num? ?? 0) / 1024).toStringAsFixed(0)} KB'),
          Text('Free Heap: ${(widget.client.telemetry.freeHeap / 1024).toStringAsFixed(1)} KB'),
          Text('Output 1: ${widget.client.out0Pixels} px (rev=${widget.client.out0Reversed})'),
          Text('Output 2: ${widget.client.out1Pixels} px (rev=${widget.client.out1Reversed})'),
        ]),
      ],
    );
  }

  Widget _card(String title, List<Widget> children) {
    return Container(
      margin: const EdgeInsets.only(bottom: 12),
      padding: const EdgeInsets.all(14),
      decoration: BoxDecoration(
        color: const Color(0xFF131320),
        borderRadius: BorderRadius.circular(12),
        border: Border.all(color: const Color(0xFF2B2B45)),
      ),
      child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
        Text(title, style: const TextStyle(color: Color(0xFF22D3EE), fontWeight: FontWeight.bold)),
        const SizedBox(height: 8),
        ...children,
      ]),
    );
  }
}

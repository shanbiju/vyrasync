import 'package:flutter/material.dart';
import '../vyra_client.dart';

class CalibrationScreen extends StatelessWidget {
  final VyraClient client;
  const CalibrationScreen({super.key, required this.client});

  @override
  Widget build(BuildContext context) {
    return ListView(
      padding: const EdgeInsets.all(14),
      children: [
        _card('Live LED Strip Length Calibration', [
          Row(children: [
            DropdownButton<int>(
              value: client.calOutput,
              items: const [
                DropdownMenuItem(value: 0, child: Text('Output 1 (D5 / GPIO 5)')),
                DropdownMenuItem(value: 1, child: Text('Output 2 (GPIO 19)')),
              ],
              onChanged: (v) {
                client.calOutput = v ?? 0;
                client.calPixels = client.calOutput == 0 ? client.out0Pixels : client.out1Pixels;
              },
            ),
            const Spacer(),
            ElevatedButton(
              onPressed: () {
                client.calActive = true;
                client.calPixels = client.calOutput == 0 ? client.out0Pixels : client.out1Pixels;
                client.send({'type': 'calibration_start', 'output_id': client.calOutput});
              },
              child: const Text('Start'),
            ),
          ]),
          const SizedBox(height: 10),
          Text('Target Pixels: ${client.calPixels} (${(client.calPixels / 60.0).toStringAsFixed(2)} m @ 60 px/m)'),
          Slider(
            min: 1,
            max: 900,
            value: client.calPixels.toDouble().clamp(1.0, 900.0),
            onChanged: (v) {
              client.calPixels = v.round();
              if (client.calActive) {
                client.send({'type': 'calibration_length', 'output_id': client.calOutput, 'pixel_count': client.calPixels, 'endpoint_marker': client.calMarker});
              }
            },
          ),
          Row(mainAxisAlignment: MainAxisAlignment.spaceEvenly, children: [
            for (final delta in [-10, -1, 1, 10])
              OutlinedButton(
                onPressed: () {
                  client.calPixels = (client.calPixels + delta).clamp(1, 900);
                  if (client.calActive) {
                    client.send({'type': 'calibration_length', 'output_id': client.calOutput, 'pixel_count': client.calPixels, 'endpoint_marker': client.calMarker});
                  }
                },
                child: Text('${delta > 0 ? "+" : ""}$delta'),
              ),
          ]),
          const SizedBox(height: 10),
          Row(children: [
            ElevatedButton(
              onPressed: () {
                client.calActive = false;
                if (client.calOutput == 0) client.out0Pixels = client.calPixels;
                else client.out1Pixels = client.calPixels;
                client.send({'type': 'calibration_save', 'output_id': client.calOutput});
              },
              child: const Text('Save to NVS'),
            ),
            const SizedBox(width: 8),
            OutlinedButton(
              onPressed: () {
                client.calActive = false;
                client.send({'type': 'calibration_cancel', 'output_id': client.calOutput});
              },
              child: const Text('Cancel'),
            ),
            const Spacer(),
            OutlinedButton(
              onPressed: () => client.send({'type': 'toggle_reverse', 'output_id': client.calOutput}),
              child: const Text('Reverse Dir'),
            ),
          ]),
        ]),
        _card('RGB & Hardware Colour Tests', [
          Wrap(spacing: 8, runSpacing: 8, children: [
            _colorBtn('Green', const Color(0xFF22C55E), 34, 197, 94),
            _colorBtn('Red', const Color(0xFFEF4444), 239, 68, 68),
            _colorBtn('Blue', const Color(0xFF3B82F6), 59, 130, 246),
            _colorBtn('Safe White', const Color(0xFF8C8C91), 140, 140, 145),
          ]),
        ]),
      ],
    );
  }

  Widget _colorBtn(String label, Color col, int r, int g, int b) {
    return ElevatedButton(
      onPressed: () {
        client.calColor = col;
        client.send({'type': 'calibration_color', 'output_id': client.calOutput, 'r': r, 'g': g, 'b': b});
      },
      child: Text(label),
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

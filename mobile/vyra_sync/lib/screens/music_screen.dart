import 'package:flutter/material.dart';
import '../vyra_client.dart';
import '../widgets/spectrum_chart.dart';
import '../widgets/strip_preview.dart';

class MusicScreen extends StatelessWidget {
  final VyraClient client;
  const MusicScreen({super.key, required this.client});

  static const modes = [
    'automatic', 'concert', 'vibe', 'rave', 'bass', 'stereo', 'ambient', 'static', 'sleep'
  ];

  @override
  Widget build(BuildContext context) {
    final t = client.telemetry;
    return ListView(
      padding: const EdgeInsets.all(14),
      children: [
        _card('Live Virtual LED Strips', [
          SizedBox(
            height: 92,
            width: double.infinity,
            child: CustomPaint(
              painter: StripPreviewPainter(
                pixelCount0: client.out0Pixels,
                pixelCount1: client.out1Pixels,
                leftRms: t.leftRms,
                rightRms: t.rightRms,
                balance: t.balance,
                power: client.power,
                calActive: client.calActive,
                calOutput: client.calOutput,
                calPixels: client.calPixels,
                calColor: client.calColor,
                calMarker: client.calMarker,
              ),
            ),
          ),
        ]),
        _card('Stereo Audio & 16-Band Spectrum (${t.musicState})', [
          Wrap(spacing: 8, runSpacing: 6, children: [
            _pill('BPM: ${t.bpm > 0 ? t.bpm.toStringAsFixed(0) : "--"}'),
            _pill('BAL: ${t.balance >= 0 ? "+" : ""}${t.balance.toStringAsFixed(2)}'),
            _pill('BEAT', highlight: t.beat),
            _pill('HEAP: ${(t.freeHeap / 1024).round()} KB'),
          ]),
          const SizedBox(height: 10),
          Row(children: [
            Expanded(child: LinearProgressIndicator(value: t.leftRms.clamp(0.0, 1.0), color: const Color(0xFFA855F7))),
            const SizedBox(width: 10),
            Expanded(child: LinearProgressIndicator(value: t.rightRms.clamp(0.0, 1.0), color: const Color(0xFF22D3EE))),
          ]),
          const SizedBox(height: 10),
          SizedBox(
            height: 96,
            width: double.infinity,
            child: CustomPaint(painter: SpectrumChartPainter(bands: t.bands, balance: t.balance)),
          ),
        ]),
        _card('Operating Mode & Brightness', [
          DropdownButton<String>(
            value: modes.contains(client.mode) ? client.mode : 'automatic',
            isExpanded: true,
            items: modes.map((m) => DropdownMenuItem(value: m, child: Text(m.toUpperCase()))).toList(),
            onChanged: (v) {
              if (v == null) return;
              client.mode = v;
              client.send({'type': 'set_mode', 'mode': v});
            },
          ),
          const SizedBox(height: 8),
          Text('Brightness: ${client.brightness}'),
          Slider(
            min: 0,
            max: 255,
            value: client.brightness.toDouble(),
            onChanged: (v) {
              client.brightness = v.round();
              client.send({'type': 'set_brightness', 'brightness': client.brightness, 'persist': false});
            },
            onChangeEnd: (v) => client.send({'type': 'set_brightness', 'brightness': v.round(), 'persist': true}),
          ),
        ]),
      ],
    );
  }

  Widget _pill(String txt, {bool highlight = false}) {
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 4),
      decoration: BoxDecoration(
        color: highlight ? const Color(0xFFA855F7) : const Color(0xFF1B1B2E),
        borderRadius: BorderRadius.circular(6),
        border: Border.all(color: const Color(0xFF2B2B45)),
      ),
      child: Text(txt, style: TextStyle(fontSize: 12, fontWeight: FontWeight.bold, color: highlight ? const Color(0xFF0B0B12) : const Color(0xFFF5F5FA))),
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

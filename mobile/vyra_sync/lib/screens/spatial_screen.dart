import 'package:flutter/material.dart';
import '../vyra_client.dart';

class SpatialScreen extends StatelessWidget {
  final VyraClient client;
  const SpatialScreen({super.key, required this.client});

  @override
  Widget build(BuildContext context) {
    return ListView(
      padding: const EdgeInsets.all(14),
      children: [
        _card('Stereo Spatial Lighting (VYRA Spatial)', [
          SwitchListTile(
            title: const Text('Stereo Spatial Mapping'),
            subtitle: const Text('Left audio activates left lighting; right activates right'),
            value: client.stereoEnabled,
            onChanged: (v) {
              client.stereoEnabled = v;
              client.send({'type': 'set_stereo', 'enabled': v, 'swap_lr': client.swapLr, 'separation': client.stereoSeparation, 'persist': true});
            },
          ),
          SwitchListTile(
            title: const Text('Swap Left / Right Channels'),
            value: client.swapLr,
            onChanged: (v) {
              client.swapLr = v;
              client.send({'type': 'set_stereo', 'enabled': client.stereoEnabled, 'swap_lr': v, 'separation': client.stereoSeparation, 'persist': true});
            },
          ),
          Text('Stereo Separation: ${(client.stereoSeparation * 100).round()}%'),
          Slider(
            min: 0.0,
            max: 1.0,
            value: client.stereoSeparation.clamp(0.0, 1.0),
            onChanged: (v) {
              client.stereoSeparation = v;
              client.send({'type': 'set_stereo', 'enabled': client.stereoEnabled, 'swap_lr': client.swapLr, 'separation': v, 'persist': false});
            },
            onChangeEnd: (v) => client.send({'type': 'set_stereo', 'enabled': client.stereoEnabled, 'swap_lr': client.swapLr, 'separation': v, 'persist': true}),
          ),
        ]),
        _card('Audio Synchronization Delay', [
          Text('Lighting Delay: ${client.delayMs} ms (0–500 ms)'),
          const Text('Increase if lights react ahead of a Bluetooth speaker.', style: TextStyle(fontSize: 12, color: Color(0xFF94A3B8))),
          Slider(
            min: 0,
            max: 500,
            value: client.delayMs.toDouble(),
            onChanged: (v) {
              client.delayMs = v.round();
              client.send({'type': 'set_delay', 'delay_ms': client.delayMs, 'persist': false});
            },
            onChangeEnd: (v) => client.send({'type': 'set_delay', 'delay_ms': v.round(), 'persist': true}),
          ),
        ]),
        _card('Optional Dual Bluetooth Audio Guide (Samsung Galaxy)', [
          const Text(
            '1. Pair your phone to VYRA Core AND your Bluetooth speaker.\n'
            '2. Open Quick Settings -> Media Output.\n'
            '3. Check both VYRA Core and your Bluetooth speaker.\n'
            '4. Adjust Lighting Delay above if lights lead the speaker.',
            style: TextStyle(fontSize: 13, height: 1.45, color: Color(0xFFF5F5FA)),
          ),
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

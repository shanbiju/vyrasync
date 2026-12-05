import 'package:flutter/material.dart';

class StripPreviewPainter extends CustomPainter {
  final int pixelCount0;
  final int pixelCount1;
  final double leftRms;
  final double rightRms;
  final double balance;
  final bool power;
  final bool calActive;
  final int calOutput;
  final int calPixels;
  final Color calColor;
  final bool calMarker;

  StripPreviewPainter({
    required this.pixelCount0,
    required this.pixelCount1,
    required this.leftRms,
    required this.rightRms,
    required this.balance,
    required this.power,
    required this.calActive,
    required this.calOutput,
    required this.calPixels,
    required this.calColor,
    required this.calMarker,
  });

  @override
  void paint(Canvas canvas, Size size) {
    final bg = Paint()..color = const Color(0xFF07070D);
    canvas.drawRRect(RRect.fromRectAndRadius(Offset.zero & size, const Radius.circular(8)), bg);

    final eng = leftRms > rightRms ? leftRms : rightRms;
    final pos = 0.5 + 0.38 * balance.clamp(-1.0, 1.0);

    for (int o = 0; o < 2; o++) {
      final rawN = (calActive && calOutput == o) ? calPixels : (o == 0 ? pixelCount0 : pixelCount1);
      final n = rawN.clamp(1, 60);
      final y = o == 0 ? size.height * 0.32 : size.height * 0.72;
      final step = (size.width - 24) / n;

      for (int i = 0; i < n; i++) {
        Color col = const Color(0xFF161624);
        if (calActive && calOutput == o) {
          col = (i == n - 1 && calMarker) ? const Color(0xFFEF4444) : calColor.withOpacity(0.75);
        } else if (power && eng > 0.02) {
          final norm = n > 1 ? i / (n - 1) : 0.5;
          final dist = (norm - pos).abs() / 0.22;
          if (dist < 1.0) {
            final f = (1.0 - dist * dist) * (0.4 + eng * 1.2).clamp(0.0, 1.0);
            final base = o == 0 ? const Color(0xFFA855F7) : const Color(0xFF22D3EE);
            col = Color.lerp(const Color(0xFF161624), base, f) ?? base;
          }
        }
        canvas.drawCircle(Offset(12 + (i + 0.5) * step, y), 4.2, Paint()..color = col);
      }
    }
  }

  @override
  bool shouldRepaint(covariant StripPreviewPainter oldDelegate) => true;
}

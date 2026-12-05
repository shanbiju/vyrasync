import 'package:flutter/material.dart';

class SpectrumChartPainter extends CustomPainter {
  final List<double> bands;
  final double balance;

  SpectrumChartPainter({required this.bands, required this.balance});

  @override
  void paint(Canvas canvas, Size size) {
    canvas.drawRRect(
      RRect.fromRectAndRadius(Offset.zero & size, const Radius.circular(8)),
      Paint()..color = const Color(0xFF07070D),
    );

    final bw = (size.width - 16) / 16.0;
    final maxH = size.height - 20;
    for (int i = 0; i < 16; i++) {
      final val = (i < bands.length ? bands[i] : 0.0).clamp(0.0, 1.0);
      final bh = (val * maxH).clamp(2.0, maxH);
      final col = i < 5
          ? const Color(0xFFA855F7)
          : (i < 11 ? const Color(0xFF22D3EE) : const Color(0xFFF5F5FA));
      canvas.drawRect(
        Rect.fromLTWH(8 + i * bw + 2, size.height - 14 - bh, (bw - 4).clamp(2.0, 40.0), bh),
        Paint()..color = col,
      );
    }

    // Stereo balance needle along bottom
    final by = size.height - 6;
    canvas.drawLine(Offset(10, by), Offset(size.width - 10, by), Paint()..color = const Color(0xFF2B2B45)..strokeWidth = 2);
    final nx = size.width * 0.5 + balance.clamp(-1.0, 1.0) * (size.width * 0.42);
    canvas.drawCircle(Offset(nx, by), 4.5, Paint()..color = balance >= 0 ? const Color(0xFF22D3EE) : const Color(0xFFA855F7));
  }

  @override
  bool shouldRepaint(covariant SpectrumChartPainter oldDelegate) => true;
}

import 'dart:async';
import 'dart:convert';
import 'package:flutter/material.dart';
import 'package:http/http.dart' as http;
import 'package:web_socket_channel/web_socket_channel.dart';

class VyraTelemetry {
  final double leftRms;
  final double rightRms;
  final double balance;
  final double bpm;
  final bool beat;
  final String musicState;
  final List<double> bands;
  final int freeHeap;

  const VyraTelemetry({
    this.leftRms = 0,
    this.rightRms = 0,
    this.balance = 0,
    this.bpm = 0,
    this.beat = false,
    this.musicState = 'SILENCE',
    this.bands = const [],
    this.freeHeap = 0,
  });

  factory VyraTelemetry.fromJson(Map<String, dynamic> d) {
    final rawBands = (d['bands'] as List<dynamic>? ?? [])
        .map((e) => (e as num).toDouble())
        .toList();
    return VyraTelemetry(
      leftRms: (d['left_rms'] as num?)?.toDouble() ?? 0,
      rightRms: (d['right_rms'] as num?)?.toDouble() ?? 0,
      balance: (d['balance'] as num?)?.toDouble() ?? 0,
      bpm: (d['bpm'] as num?)?.toDouble() ?? 0,
      beat: d['beat'] == true,
      musicState: d['music_state']?.toString() ?? 'SILENCE',
      bands: rawBands,
      freeHeap: (d['free_heap'] as num?)?.toInt() ?? 0,
    );
  }
}

class VyraClient extends ChangeNotifier {
  String host;
  WebSocketChannel? _channel;
  StreamSubscription? _sub;
  Timer? _reconnectTimer;

  bool connected = false;
  bool power = true;
  String mode = 'automatic';
  String palette = 'purple_cyan';
  int brightness = 160;
  int delayMs = 0;
  bool stereoEnabled = true;
  bool swapLr = false;
  double stereoSeparation = 0.85;
  int out0Pixels = 30;
  int out1Pixels = 30;
  bool out0Reversed = false;
  bool out1Reversed = false;
  bool calActive = false;
  int calOutput = 0;
  int calPixels = 30;
  Color calColor = const Color(0xFF22C55E);
  bool calMarker = true;
  Map<String, dynamic> deviceInfo = const {};
  VyraTelemetry telemetry = const VyraTelemetry();

  VyraClient({this.host = '192.168.4.1'});

  void connect([String? newHost]) {
    if (newHost != null && newHost.trim().isNotEmpty) {
      host = newHost.trim();
    }
    disconnect();
    try {
      _channel = WebSocketChannel.connect(Uri.parse('ws://$host/ws'));
      connected = true;
      notifyListeners();
      syncStatus();
      _sub = _channel!.stream.listen(
        (event) {
          final data = jsonDecode(event.toString()) as Map<String, dynamic>;
          if (data['type'] == 'telemetry') {
            telemetry = VyraTelemetry.fromJson(data);
            notifyListeners();
          }
        },
        onDone: _scheduleReconnect,
        onError: (_) => _scheduleReconnect(),
      );
    } catch (_) {
      _scheduleReconnect();
    }
  }

  void _scheduleReconnect() {
    connected = false;
    notifyListeners();
    _reconnectTimer?.cancel();
    _reconnectTimer = Timer(const Duration(seconds: 2), () => connect());
  }

  Future<void> syncStatus() async {
    try {
      final res = await http
          .get(Uri.parse('http://$host/api/status'))
          .timeout(const Duration(seconds: 2));
      if (res.statusCode == 200) {
        final s = jsonDecode(res.body) as Map<String, dynamic>;
        power = s['power'] == true;
        mode = s['mode']?.toString() ?? mode;
        brightness = (s['brightness'] as num?)?.toInt() ?? brightness;
        delayMs = (s['delay_ms'] as num?)?.toInt() ?? delayMs;
        stereoEnabled = s['stereo_enabled'] == true;
        swapLr = s['swap_lr'] == true;
        stereoSeparation = (s['stereo_separation'] as num?)?.toDouble() ?? stereoSeparation;
        out0Pixels = (s['out0_px'] as num?)?.toInt() ?? out0Pixels;
        out1Pixels = (s['out1_px'] as num?)?.toInt() ?? out1Pixels;
        out0Reversed = s['out0_rev'] == true;
        out1Reversed = s['out1_rev'] == true;
        notifyListeners();
      }
      final devRes = await http
          .get(Uri.parse('http://$host/api/device'))
          .timeout(const Duration(seconds: 2));
      if (devRes.statusCode == 200) {
        deviceInfo = jsonDecode(devRes.body) as Map<String, dynamic>;
        notifyListeners();
      }
    } catch (_) {}
  }

  void send(Map<String, dynamic> payload) {
    _channel?.sink.add(jsonEncode(payload));
  }

  void disconnect() {
    _reconnectTimer?.cancel();
    _sub?.cancel();
    _channel?.sink.close();
    connected = false;
  }

  @override
  void dispose() {
    disconnect();
    super.dispose();
  }
}

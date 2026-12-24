import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:provider/provider.dart';

import '../providers/mic_provider.dart';
import '../theme/app_theme.dart';

class TelaTravada extends StatefulWidget {
  const TelaTravada({super.key});

  @override
  State<TelaTravada> createState() => _TelaTravadaState();
}

class _TelaTravadaState extends State<TelaTravada> with SingleTickerProviderStateMixin {
  late final _segurando = AnimationController(vsync: this, duration: const Duration(milliseconds: 1200), reverseDuration: const Duration(milliseconds: 200))
    ..addStatusListener((s) {
      if (s == AnimationStatus.completed) _destrava();
    });
  final _dedos = <int>{};
  int? _noCadeado;

  @override
  void initState() {
    super.initState();
    SystemChrome.setEnabledSystemUIMode(SystemUiMode.immersiveSticky);
  }

  @override
  void dispose() {
    SystemChrome.setEnabledSystemUIMode(SystemUiMode.edgeToEdge);
    _segurando.dispose();
    super.dispose();
  }

  void _destrava() {
    HapticFeedback.mediumImpact();
    context.read<MicProvider>().trava(false);
  }

  void _desce(PointerDownEvent e) {
    _dedos.add(e.pointer);
    if (_dedos.length == 1 && _noCadeado == e.pointer) {
      _segurando.forward();
    } else {
      _solta();
    }
  }

  void _sobe(PointerEvent e) {
    _dedos.remove(e.pointer);
    if (!mounted) return;
    if (e.pointer == _noCadeado) _solta();
  }

  void _solta() {
    _noCadeado = null;
    _segurando.reverse();
  }

  @override
  Widget build(BuildContext context) {
    final mic = context.watch<MicProvider>();
    final aviso = mic.situacao == 'reconectando'
        ? 'Perdi a TV. Tentando de novo.'
        : mic.mudo
            ? 'Microfone no mudo'
            : 'Microfone ligado';
    return PopScope(
      canPop: false,
      child: Listener(
        behavior: HitTestBehavior.opaque,
        onPointerDown: _desce,
        onPointerUp: _sobe,
        onPointerCancel: _sobe,
        child: Material(
          color: Colors.black,
          child: SafeArea(
            child: Align(
              alignment: const Alignment(0, -0.75),
              child: Column(
                mainAxisSize: MainAxisSize.min,
                children: [
                  Semantics(
                    button: true,
                    label: 'Destravar a tela',
                    onTap: _destrava,
                    child: Listener(
                      onPointerDown: (e) => _noCadeado = e.pointer,
                      child: SizedBox.square(
                        dimension: 96,
                        child: Stack(alignment: Alignment.center, children: [
                          SizedBox.square(
                            dimension: 88,
                            child: AnimatedBuilder(
                              animation: _segurando,
                              builder: (_, _) => CircularProgressIndicator(value: _segurando.value, strokeWidth: 4, color: Cores.lampada, backgroundColor: Cores.madeira),
                            ),
                          ),
                          const Icon(Icons.lock_rounded, size: 36, color: Cores.luzFraca),
                        ]),
                      ),
                    ),
                  ),
                  const SizedBox(height: 16),
                  const Text('Segure o cadeado pra destravar', style: TextStyle(color: Cores.luzFraca)),
                  const SizedBox(height: 8),
                  Text(aviso, style: const TextStyle(color: Cores.luzFraca)),
                ],
              ),
            ),
          ),
        ),
      ),
    );
  }
}

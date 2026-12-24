import 'package:flutter/material.dart';

import '../theme/app_theme.dart';

class BotaoNoAr extends StatelessWidget {
  const BotaoNoAr({super.key, required this.ligado, required this.conectando, required this.mudo, required this.nivel, required this.aoTocar});

  final bool ligado, conectando, mudo;
  final double nivel;
  final VoidCallback? aoTocar;

  @override
  Widget build(BuildContext context) {
    final aceso = ligado && !conectando && !mudo;
    return Semantics(
      button: true,
      label: ligado ? 'Desligar microfone' : 'Ligar microfone',
      excludeSemantics: true,
      child: CustomPaint(
        painter: _Ondas(aceso ? nivel : 0),
        child: Center(
          child: Material(
            color: aceso ? Cores.noAr : Cores.madeira,
            shape: CircleBorder(side: BorderSide(color: aceso ? Cores.noAr : (aoTocar == null ? Cores.fio : Cores.lampada), width: 3)),
            clipBehavior: Clip.antiAlias,
            child: InkWell(
              onTap: aoTocar,
              child: SizedBox.square(
                dimension: 184,
                child: Column(
                  mainAxisAlignment: MainAxisAlignment.center,
                  children: [
                    if (conectando)
                      const SizedBox.square(dimension: 56, child: CircularProgressIndicator(color: Cores.lampada))
                    else
                      Icon(mudo && ligado ? Icons.mic_off_rounded : Icons.mic_rounded,
                          size: 72, color: aceso ? Cores.palco : (aoTocar == null ? Cores.luzFraca : Cores.lampada)),
                    const SizedBox(height: 6),
                    Text(
                      conectando ? 'Conectando' : (ligado ? 'Desligar' : 'Ligar'),
                      style: TextStyle(fontSize: 19, fontWeight: FontWeight.w700, color: aceso ? Cores.palco : Cores.luz),
                    ),
                  ],
                ),
              ),
            ),
          ),
        ),
      ),
    );
  }
}

class _Ondas extends CustomPainter {
  _Ondas(this.nivel);
  final double nivel;

  @override
  void paint(Canvas c, Size s) {
    final centro = s.center(Offset.zero);
    for (var i = 1; i <= 3; i++) {
      final forca = (nivel * 3.2 - (i - 1) * 0.55).clamp(0.0, 1.0);
      if (forca <= 0) continue;
      c.drawCircle(centro, 94.0 + i * 13, Paint()
        ..style = PaintingStyle.stroke
        ..strokeWidth = 6
        ..color = Cores.noAr.withValues(alpha: forca * (0.75 - i * 0.17)));
    }
  }

  @override
  bool shouldRepaint(_Ondas o) => o.nivel != nivel;
}

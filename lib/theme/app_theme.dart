import 'package:flutter/material.dart';

abstract final class Cores {
  static const palco = Color(0xFF17110F);
  static const madeira = Color(0xFF261C18);
  static const fio = Color(0xFF45352D);
  static const luz = Color(0xFFFFE9CF);
  static const luzFraca = Color(0xFFB59E8B);
  static const noAr = Color(0xFFFF4B33);
  static const lampada = Color(0xFFFFB84D);
}

ThemeData temaJordyMic() {
  final esquema = ColorScheme.fromSeed(seedColor: Cores.noAr, brightness: Brightness.dark).copyWith(
    surface: Cores.palco,
    onSurface: Cores.luz,
    onSurfaceVariant: Cores.luzFraca,
    primary: Cores.lampada,
    onPrimary: Cores.palco,
    outline: Cores.fio,
    error: Cores.noAr,
  );
  return ThemeData(
    colorScheme: esquema,
    scaffoldBackgroundColor: Cores.palco,
    appBarTheme: const AppBarTheme(backgroundColor: Cores.palco, scrolledUnderElevation: 0),
    bottomSheetTheme: const BottomSheetThemeData(backgroundColor: Cores.madeira, showDragHandle: true),
    filledButtonTheme: FilledButtonThemeData(
      style: FilledButton.styleFrom(minimumSize: const Size.fromHeight(52), textStyle: const TextStyle(fontSize: 16, fontWeight: FontWeight.w600)),
    ),
  );
}

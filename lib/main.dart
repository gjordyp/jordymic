import 'package:flutter/material.dart';
import 'package:provider/provider.dart';

import 'providers/mic_provider.dart';
import 'screens/palco_screen.dart';
import 'theme/app_theme.dart';

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  runApp(ChangeNotifierProvider(create: (_) => MicProvider(), child: const JordyMicApp()));
}

class JordyMicApp extends StatelessWidget {
  const JordyMicApp({super.key});

  @override
  Widget build(BuildContext context) =>
      MaterialApp(title: 'JordyMic', debugShowCheckedModeBanner: false, theme: temaJordyMic(), home: const PalcoScreen());
}

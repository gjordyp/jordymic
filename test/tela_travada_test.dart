import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:jordymic/providers/mic_provider.dart';
import 'package:jordymic/screens/palco_screen.dart';
import 'package:jordymic/widgets/tela_travada.dart';
import 'package:provider/provider.dart';
import 'package:shared_preferences/shared_preferences.dart';

void main() {
  testWidgets('trava, resiste a toque solto e palma, e só abre segurando o cadeado', (t) async {
    t.view.physicalSize = const Size(1080, 2340);
    t.view.devicePixelRatio = 3;
    addTearDown(t.view.reset);
    var situacao = 'no_ar';
    final telas = <Map>[];
    SharedPreferences.setMockInitialValues({'tvIp': '10.0.0.2', 'tvNome': 'TV de teste'});
    t.binding.defaultBinaryMessenger.setMockMethodCallHandler(const MethodChannel('jordymic'), (c) async {
      if (c.method == 'tela') telas.add(Map.of(c.arguments as Map));
      return c.method == 'estado' ? {'situacao': situacao, 'erro': null, 'v': List.filled(12, 0.0), 'caixa': null} : null;
    });
    final mic = MicProvider();
    await t.pumpWidget(ChangeNotifierProvider.value(value: mic, child: const MaterialApp(home: PalcoScreen())));
    await t.pump(const Duration(milliseconds: 200));
    await t.pump();
    expect(telas.last, {'acesa': true, 'travada': false});

    Future<void> trava() async {
      await t.tap(find.text('Travar tela'));
      await t.pump();
      expect(find.byType(TelaTravada), findsOneWidget);
      expect(telas.last, {'acesa': true, 'travada': true});
    }

    await trava();
    final cadeado = t.getCenter(find.byIcon(Icons.lock_rounded));
    await t.tapAt(cadeado);
    await t.pump(const Duration(milliseconds: 1500));
    expect(mic.travado, true, reason: 'toque rápido');

    final palma = await t.startGesture(const Offset(180, 700));
    final dedo = await t.startGesture(cadeado);
    await t.pump();
    await t.pump(const Duration(seconds: 3));
    expect(mic.travado, true, reason: 'palma na tela');
    await dedo.up();
    await palma.up();
    await t.pump(const Duration(milliseconds: 300));

    await t.binding.handlePopRoute();
    await t.pump();
    expect(mic.travado, true, reason: 'botão voltar');

    final segura = await t.startGesture(cadeado);
    await t.pump();
    await t.pump(const Duration(milliseconds: 1300));
    await t.pump();
    expect(mic.travado, false);
    expect(find.byType(TelaTravada), findsNothing);
    await segura.up();
    await t.pump();
    expect(t.takeException(), null);

    await trava();
    situacao = 'desligado';
    await t.pump(const Duration(milliseconds: 200));
    await t.pump();
    expect(mic.travado, false, reason: 'microfone caiu');
    expect(telas.last, {'acesa': false, 'travada': false});
    await t.pumpWidget(const SizedBox());
    mic.dispose();
  });
}

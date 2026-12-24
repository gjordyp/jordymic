import 'package:flutter/material.dart';
import 'package:provider/provider.dart';

import '../providers/mic_provider.dart';
import '../theme/app_theme.dart';
import '../widgets/botao_no_ar.dart';
import '../widgets/tela_travada.dart';
import 'ajustes_sheet.dart';
import 'conectar_tv_sheet.dart';

class PalcoScreen extends StatelessWidget {
  const PalcoScreen({super.key});

  @override
  Widget build(BuildContext context) {
    final mic = context.watch<MicProvider>();
    if (mic.travado) return const TelaTravada();
    return Scaffold(
      appBar: AppBar(
        title: const Text('JordyMic', style: TextStyle(fontWeight: FontWeight.w800)),
        actions: [IconButton(tooltip: 'Ajustes', onPressed: () => mostraAjustes(context), icon: const Icon(Icons.tune_rounded))],
      ),
      body: SafeArea(
        child: LayoutBuilder(
          builder: (context, c) => SingleChildScrollView(
            padding: const EdgeInsets.symmetric(horizontal: 24),
            child: ConstrainedBox(
              constraints: BoxConstraints(minHeight: c.maxHeight),
              child: Column(
                mainAxisAlignment: MainAxisAlignment.spaceBetween,
                children: [
                  Column(children: [
                    const SizedBox(height: 8),
                    SizedBox(
                      width: double.infinity,
                      child: SegmentedButton<Saida>(
                        segments: const [
                          ButtonSegment(value: Saida.tv, label: Text('TV'), icon: Icon(Icons.tv_rounded)),
                          ButtonSegment(value: Saida.caixa, label: Text('Caixa de som'), icon: Icon(Icons.speaker_rounded)),
                        ],
                        selected: {mic.saida},
                        onSelectionChanged: (s) => mic.trocaSaida(s.first),
                      ),
                    ),
                    const SizedBox(height: 12),
                    _Destino(mic: mic),
                    if (mic.saida == Saida.caixa)
                      SwitchListTile(
                        contentPadding: const EdgeInsets.symmetric(horizontal: 16),
                        title: const Text('Modo rápido'),
                        subtitle: const Text('Menos atraso. A música tem que tocar na TV, não neste celular'),
                        value: mic.modoRapido,
                        onChanged: mic.mudaModoRapido,
                      ),
                  ]),
                  SizedBox(
                    height: 280,
                    child: BotaoNoAr(
                      ligado: mic.ligado,
                      conectando: mic.ligado && !mic.noAr,
                      mudo: mic.mudo,
                      nivel: mic.nivel,
                      aoTocar: mic.ligado || mic.pronto ? () => _toca(context, mic) : null,
                    ),
                  ),
                  Column(children: [
                    SizedBox(height: 44, child: Center(child: _Recado(mic: mic))),
                    Wrap(alignment: WrapAlignment.center, spacing: 8, children: [
                      TextButton.icon(
                        onPressed: mic.noAr && !mic.medindo ? mic.mede : null,
                        icon: const Icon(Icons.timer_outlined),
                        label: const Text('Medir atraso'),
                      ),
                      TextButton.icon(
                        onPressed: mic.noAr ? () => mic.trava(true) : null,
                        icon: const Icon(Icons.lock_outline_rounded),
                        label: const Text('Travar tela'),
                      ),
                    ]),
                    Row(children: [
                      IconButton.outlined(
                        tooltip: mic.mudo ? 'Voltar a voz' : 'Silenciar',
                        onPressed: mic.noAr ? mic.alternaMudo : null,
                        icon: Icon(mic.mudo ? Icons.mic_off_rounded : Icons.mic_none_rounded),
                      ),
                      Expanded(
                        child: Slider(
                          value: mic.volume,
                          semanticFormatterCallback: (v) => 'Volume da voz ${(v * 100).round()}%',
                          onChanged: mic.mudaVolume,
                          onChangeEnd: (_) => mic.guardaVolume(),
                        ),
                      ),
                      SizedBox(width: 48, child: Text('${(mic.volume * 100).round()}%', textAlign: TextAlign.end)),
                    ]),
                    const SizedBox(height: 16),
                  ]),
                ],
              ),
            ),
          ),
        ),
      ),
    );
  }

  Future<void> _toca(BuildContext context, MicProvider mic) async {
    final aviso = ScaffoldMessenger.of(context);
    if (!await mic.alterna()) {
      aviso.showSnackBar(const SnackBar(content: Text('Libere o microfone nas permissões do app pra cantar.')));
    }
  }
}

class _Destino extends StatelessWidget {
  const _Destino({required this.mic});
  final MicProvider mic;

  @override
  Widget build(BuildContext context) {
    final tv = mic.saida == Saida.tv;
    final nome = tv ? mic.tv?.nome : mic.caixa;
    return Material(
      color: Cores.madeira,
      borderRadius: BorderRadius.circular(14),
      clipBehavior: Clip.antiAlias,
      child: ListTile(
        title: Text(nome ?? (tv ? 'Nenhuma TV conectada' : 'Nenhuma caixa conectada')),
        subtitle: Text(tv
            ? (nome == null ? 'Toque pra procurar no Wi-Fi' : 'Abra o karaokê no YouTube da TV')
            : (nome == null ? 'Toque pra conectar pelo Bluetooth' : mic.modoRapido ? 'Abra o karaokê na TV' : 'Abra o karaokê no YouTube deste celular')),
        trailing: Icon(nome == null ? Icons.add_rounded : Icons.swap_horiz_rounded, color: Cores.lampada),
        onTap: mic.ligado ? null : (tv ? () => mostraConectarTv(context) : mic.abreBluetooth),
      ),
    );
  }
}

class _Recado extends StatelessWidget {
  const _Recado({required this.mic});
  final MicProvider mic;

  @override
  Widget build(BuildContext context) {
    final (texto, cor) = switch (mic) {
      MicProvider(erro: final e?) => (mensagemDeErro(e), Cores.lampada),
      MicProvider(situacao: 'reconectando') => ('Perdi a TV. Tentando de novo.', Cores.lampada),
      MicProvider(noAr: true, tvOcupada: true) => ('A TV está usando a saída de som. Aguarde um pouco.', Cores.lampada),
      MicProvider(noAr: true, medindo: true) => ('Medindo com 4 bipes. Deixe o celular perto do som.', Cores.lampada),
      MicProvider(noAr: true, mudo: true) => ('Microfone no mudo', Cores.luzFraca),
      MicProvider(noAr: true, apitos: > 0) => ('Cortando microfonia. Afaste o celular do som.', Cores.lampada),
      MicProvider(noAr: true, naoOuviu: true) => ('Não ouvi os bipes. Aumente o som e chegue mais perto.', Cores.lampada),
      MicProvider(noAr: true, medidoMs: final m?) => ('Atraso medido: ${m.round()} ms', Cores.luz),
      MicProvider(noAr: true, saida: Saida.caixa, modoRapido: false) => ('O Bluetooth normal atrasa a voz. O modo rápido atrasa menos.', Cores.luzFraca),
      MicProvider(noAr: true, saida: Saida.caixa, atrasoMs: final a?) => ('Atraso: ${a.round()} ms ou mais', Cores.luzFraca),
      MicProvider(noAr: true, atrasoMs: final a?) => (
          'Atraso estimado: ${a.round()} ms${mic.perdaPct >= 1 ? ', Wi-Fi falhando' : ''}',
          Cores.luzFraca
        ),
      _ => ('', Cores.luzFraca),
    };
    return Text(texto, textAlign: TextAlign.center, maxLines: 2, style: TextStyle(color: cor, height: 1.3));
  }
}

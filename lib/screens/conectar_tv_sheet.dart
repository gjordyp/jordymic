import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:provider/provider.dart';

import '../providers/mic_provider.dart';
import '../theme/app_theme.dart';

Future<void> mostraConectarTv(BuildContext context) =>
    showModalBottomSheet(context: context, isScrollControlled: true, builder: (_) => const _ConectarTv());

class _ConectarTv extends StatefulWidget {
  const _ConectarTv();
  @override
  State<_ConectarTv> createState() => _ConectarTvState();
}

class _ConectarTvState extends State<_ConectarTv> {
  final _codigo = TextEditingController();
  List<TvAchada>? _tvs;
  TvAchada? _escolhida;
  String? _erro;
  bool _ocupado = false;

  MicProvider get _mic => context.read<MicProvider>();

  @override
  void initState() {
    super.initState();
    _procura();
  }

  @override
  void dispose() {
    _codigo.dispose();
    super.dispose();
  }

  Future<void> _tenta(Future<void> Function() f) async {
    setState(() {
      _ocupado = true;
      _erro = null;
    });
    try {
      await f();
    } on PlatformException catch (e) {
      _erro = mensagemDeErro(e.code);
      if (e.code == 'codigo_errado') _codigo.clear();
      if (e.code == 'codigo_expirou') _escolhida = null;
    }
    if (mounted) setState(() => _ocupado = false);
  }

  Future<void> _procura() => _tenta(() async {
        _tvs = null;
        final l = await _mic.procura();
        _tvs = l;
      });

  Future<void> _escolhe(TvAchada t) => _tenta(() async {
        if (t.pareada) {
          await _mic.escolheTv(t);
          if (mounted) Navigator.pop(context);
          return;
        }
        await _mic.pedeCodigo(t.ip);
        _codigo.clear();
        _escolhida = t;
      });

  Future<void> _confirma() => _tenta(() async {
        await _mic.confirma(_escolhida!.ip, _codigo.text);
        await _mic.escolheTv(_escolhida!);
        if (mounted) Navigator.pop(context);
      });

  @override
  Widget build(BuildContext context) {
    final mq = MediaQuery.of(context);
    return SingleChildScrollView(
      padding: EdgeInsets.fromLTRB(24, 0, 24, 24 + mq.viewInsets.bottom + mq.padding.bottom),
      child: Column(
        mainAxisSize: MainAxisSize.min,
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Text(_escolhida == null ? 'Escolha a TV' : 'Digite o código da TV', style: Theme.of(context).textTheme.titleLarge),
          const SizedBox(height: 16),
          if (_escolhida == null) ..._lista() else ..._campo(),
          if (_erro != null) Padding(padding: const EdgeInsets.only(top: 16), child: Text(_erro!, style: const TextStyle(color: Cores.lampada))),
        ],
      ),
    );
  }

  List<Widget> _lista() => [
        if (_tvs == null && _ocupado)
          const Padding(padding: EdgeInsets.symmetric(vertical: 24), child: Center(child: CircularProgressIndicator()))
        else if (_tvs?.isEmpty ?? true)
          const Text('Nenhuma TV com o JordyMic apareceu. Ligue a TV e use o mesmo Wi-Fi nos dois.', style: TextStyle(color: Cores.luzFraca, height: 1.4))
        else
          for (final t in _tvs!)
            ListTile(
              contentPadding: EdgeInsets.zero,
              leading: const Icon(Icons.tv_rounded, color: Cores.lampada),
              title: Text(t.nome),
              subtitle: Text(t.pareada ? 'Já conectada antes' : t.ip),
              trailing: const Icon(Icons.chevron_right_rounded),
              onTap: _ocupado ? null : () => _escolhe(t),
            ),
        const SizedBox(height: 16),
        OutlinedButton(onPressed: _ocupado ? null : _procura, child: const Text('Procurar de novo')),
      ];

  List<Widget> _campo() => [
        Text('Ele aparece num aviso no canto da ${_escolhida!.nome}.', style: const TextStyle(color: Cores.luzFraca)),
        const SizedBox(height: 16),
        TextField(
          controller: _codigo,
          autofocus: true,
          keyboardType: TextInputType.number,
          maxLength: 6,
          textAlign: TextAlign.center,
          inputFormatters: [FilteringTextInputFormatter.digitsOnly],
          style: const TextStyle(fontSize: 32, letterSpacing: 10, fontWeight: FontWeight.w600),
          decoration: const InputDecoration(border: OutlineInputBorder(), counterText: '', hintText: '000000'),
          onChanged: (_) => setState(() {}),
        ),
        const SizedBox(height: 16),
        FilledButton(onPressed: _ocupado || _codigo.text.length != 6 ? null : _confirma, child: const Text('Conectar')),
        TextButton(onPressed: _ocupado ? null : () => setState(() => _escolhida = null), child: const Text('Voltar')),
      ];
}

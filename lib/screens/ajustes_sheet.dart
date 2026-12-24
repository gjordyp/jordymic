import 'package:flutter/material.dart';
import 'package:package_info_plus/package_info_plus.dart';
import 'package:provider/provider.dart';

import '../providers/mic_provider.dart';
import '../theme/app_theme.dart';

Future<void> mostraAjustes(BuildContext context) =>
    showModalBottomSheet(context: context, isScrollControlled: true, builder: (_) => const _Ajustes());

class _Ajustes extends StatelessWidget {
  const _Ajustes();

  @override
  Widget build(BuildContext context) {
    final mic = context.watch<MicProvider>();
    final mq = MediaQuery.of(context);
    return SingleChildScrollView(
      padding: EdgeInsets.fromLTRB(24, 0, 24, 16 + mq.viewInsets.bottom + mq.padding.bottom),
      child: Column(
        mainAxisSize: MainAxisSize.min,
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Text('Ajustes', style: Theme.of(context).textTheme.titleLarge),
          const SizedBox(height: 8),
          SwitchListTile(
            contentPadding: EdgeInsets.zero,
            title: const Text('Cortar microfonia'),
            subtitle: const Text('Abafa o apito quando o celular chega perto do som'),
            value: mic.antiMicrofonia,
            onChanged: (v) => mic.opcoes(anti: v),
          ),
          SwitchListTile(
            contentPadding: EdgeInsets.zero,
            title: const Text('Calar entre as frases'),
            subtitle: const Text('Fecha o microfone quando você não está cantando'),
            value: mic.cortaRuido,
            onChanged: (v) => mic.opcoes(ruido: v),
          ),
          if (mic.tv != null)
            ListTile(
              contentPadding: EdgeInsets.zero,
              title: Text('Esquecer ${mic.tv!.nome}'),
              subtitle: const Text('Vai pedir o código de novo na próxima vez'),
              trailing: const Icon(Icons.link_off_rounded),
              onTap: mic.esqueceTv,
            ),
          const SizedBox(height: 12),
          FutureBuilder(
            future: PackageInfo.fromPlatform(),
            builder: (_, s) => Text(
              s.hasData ? 'JordyMic v${s.data!.version} (${s.data!.buildNumber})' : '',
              textAlign: TextAlign.center,
              style: const TextStyle(color: Cores.luzFraca, fontSize: 13),
            ),
          ),
        ],
      ),
    );
  }
}

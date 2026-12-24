import 'dart:async';

import 'package:flutter/services.dart';
import 'package:flutter/widgets.dart';
import 'package:shared_preferences/shared_preferences.dart';

enum Saida { tv, caixa }

class TvAchada {
  const TvAchada(this.ip, this.nome, this.pareada);
  final String ip, nome;
  final bool pareada;
}

String mensagemDeErro(String codigo) => switch (codigo) {
      'codigo_errado' => 'Código errado. Confira os números na TV.',
      'codigo_expirou' => 'O código venceu. Peça outro.',
      'espere' => 'Espere uns segundos e peça o código de novo.',
      'nao_pareada' => 'Esta TV não reconhece mais o celular. Conecte de novo.',
      'sem_resposta' => 'A TV não respondeu. Veja se ela está ligada e no mesmo Wi-Fi.',
      'sem_microfone' => 'Não deu pra abrir o microfone. Feche outros apps que estejam gravando.',
      'sem_caixa' => 'Nenhuma caixa conectada. Conecte pelo Bluetooth e tente de novo.',
      'sem_modo_rapido' => 'Esta caixa não aceitou o modo rápido. Desligue ele e tente de novo.',
      'caixa_saiu' => 'A caixa desconectou, então desliguei o microfone.',
      _ => 'Algo deu errado. Tente de novo.',
    };

class MicProvider extends ChangeNotifier with WidgetsBindingObserver {
  MicProvider() {
    WidgetsBinding.instance.addObserver(this);
    _carrega();
  }

  static const _canal = MethodChannel('jordymic');
  late SharedPreferences _prefs;
  Timer? _relogio;
  bool _lendo = false;

  Saida saida = Saida.tv;
  TvAchada? tv;
  double volume = 0.6;
  bool antiMicrofonia = true, cortaRuido = true, modoRapido = false, mudo = false;
  String situacao = 'desligado';
  String? erro, caixa;
  double nivel = 0;
  int apitos = 0;
  double? atrasoMs;
  double perdaPct = 0;
  bool tvOcupada = false, medindo = false, naoOuviu = false;
  double? medidoMs;
  bool travado = false;
  bool _acesa = false;

  bool get ligado => situacao != 'desligado';
  bool get noAr => situacao == 'no_ar';
  bool get pronto => saida == Saida.tv ? tv != null : caixa != null;

  Future<void> _carrega() async {
    _prefs = await SharedPreferences.getInstance();
    saida = Saida.values[_prefs.getInt('saida') ?? 0];
    volume = _prefs.getDouble('volumeCanto') ?? 0.6;
    antiMicrofonia = _prefs.getBool('anti') ?? true;
    cortaRuido = _prefs.getBool('ruido') ?? true;
    modoRapido = _prefs.getBool('rapido') ?? false;
    final ip = _prefs.getString('tvIp');
    if (ip != null) tv = TvAchada(ip, _prefs.getString('tvNome') ?? 'TV', true);
    await _ajusta();
    _liga();
    notifyListeners();
  }

  void _liga() => _relogio ??= Timer.periodic(const Duration(milliseconds: 80), (_) => _le());

  @override
  void didChangeAppLifecycleState(AppLifecycleState s) {
    if (s == AppLifecycleState.resumed) {
      _liga();
    } else if (s == AppLifecycleState.paused) {
      _relogio?.cancel();
      _relogio = null;
    }
  }

  Future<void> _le() async {
    if (_lendo) return;
    _lendo = true;
    try {
      final m = (await _canal.invokeMapMethod<String, dynamic>('estado'))!;
      final v = (m['v'] as List).cast<double>();
      situacao = m['situacao'] as String;
      erro = m['erro'] as String?;
      if (!ligado) {
        _esqueceMedida();
        travado = false;
      }
      if (ligado != _acesa) await _tela();
      caixa = m['caixa'] as String?;
      nivel = v[0];
      apitos = v[1].toInt();
      atrasoMs = _atraso(v);
      final total = v[7] + v[8];
      perdaPct = total > 0 ? v[7] / total * 100 : 0;
      tvOcupada = v[10] > 0;
      notifyListeners();
    } finally {
      _lendo = false;
    }
  }

  double? _atraso(List<double> v) {
    if (!noAr || v[3] < 0) return null;
    final novo = saida == Saida.tv ? (v[4] < 0 || v[6] <= 0 ? null : v[3] + v[4] / 2 + v[5] + v[6] + 5) : (v[11] < 0 ? null : v[3] + v[11]);
    if (novo == null) return null;
    final antes = atrasoMs;
    return antes == null ? novo : antes + (novo - antes) * 0.08;
  }

  Future<void> _ajusta() => _canal.invokeMethod('ajusta', {'ganho': volume * volume * 5, 'anti': antiMicrofonia, 'porta': cortaRuido, 'mudo': mudo});

  Future<bool> alterna() async {
    if (ligado) {
      await _canal.invokeMethod('desliga');
      return true;
    }
    if (await _canal.invokeMethod<bool>('permissao') != true) return false;
    mudo = false;
    await _ajusta();
    await _canal.invokeMethod('liga', {'ip': saida == Saida.tv ? tv!.ip : null, 'rapido': modoRapido});
    return true;
  }

  Future<void> _tela() {
    _acesa = ligado;
    return _canal.invokeMethod('tela', {'acesa': ligado, 'travada': travado});
  }

  void trava(bool v) {
    travado = v && ligado;
    _tela();
    notifyListeners();
  }

  void _esqueceMedida() {
    medidoMs = null;
    naoOuviu = false;
  }

  Future<void> mede() async {
    if (medindo || !noAr) return;
    _esqueceMedida();
    medindo = true;
    notifyListeners();
    try {
      final ms = await _canal.invokeMethod<double>('mede') ?? -2;
      if (noAr) {
        medidoMs = ms >= 0 ? ms : null;
        naoOuviu = ms == -1;
      }
    } finally {
      medindo = false;
      notifyListeners();
    }
  }

  Future<void> trocaSaida(Saida s) async {
    if (s == saida) return;
    if (ligado) await _canal.invokeMethod('desliga');
    saida = s;
    atrasoMs = null;
    await _prefs.setInt('saida', s.index);
    await limpaErro();
  }

  void mudaVolume(double v) {
    volume = v;
    _ajusta();
    notifyListeners();
  }

  Future<void> guardaVolume() => _prefs.setDouble('volumeCanto', volume);

  void alternaMudo() {
    mudo = !mudo;
    _ajusta();
    notifyListeners();
  }

  Future<void> opcoes({bool? anti, bool? ruido}) async {
    antiMicrofonia = anti ?? antiMicrofonia;
    cortaRuido = ruido ?? cortaRuido;
    await _ajusta();
    await _prefs.setBool('anti', antiMicrofonia);
    await _prefs.setBool('ruido', cortaRuido);
    notifyListeners();
  }

  Future<void> mudaModoRapido(bool v) async {
    if (ligado && saida == Saida.caixa) await _canal.invokeMethod('desliga');
    modoRapido = v;
    atrasoMs = null;
    await _prefs.setBool('rapido', v);
    await limpaErro();
  }

  Future<List<TvAchada>> procura() async {
    final l = await _canal.invokeListMethod<Map<Object?, Object?>>('procura') ?? [];
    return [for (final m in l) TvAchada(m['ip'] as String, m['nome'] as String, m['pareada'] == '1')];
  }

  Future<void> pedeCodigo(String ip) => _canal.invokeMethod('pedeCodigo', ip);
  Future<void> confirma(String ip, String codigo) => _canal.invokeMethod('confirma', {'ip': ip, 'codigo': codigo});

  Future<void> escolheTv(TvAchada t) async {
    tv = TvAchada(t.ip, t.nome, true);
    await _prefs.setString('tvIp', t.ip);
    await _prefs.setString('tvNome', t.nome);
    await limpaErro();
  }

  Future<void> esqueceTv() async {
    if (tv == null) return;
    if (ligado) await _canal.invokeMethod('desliga');
    await _canal.invokeMethod('esquece', tv!.ip);
    await _prefs.remove('tvIp');
    tv = null;
    notifyListeners();
  }

  Future<void> limpaErro() async {
    erro = null;
    await _canal.invokeMethod('limpaErro');
    notifyListeners();
  }

  Future<void> abreBluetooth() => _canal.invokeMethod('abreBluetooth');

  @override
  void dispose() {
    WidgetsBinding.instance.removeObserver(this);
    _relogio?.cancel();
    super.dispose();
  }
}

#!/usr/bin/env python3
"""Caracterização da planta térmica (issue #25).

Lê um ou mais ensaios em degrau (CSV com colunas time_s, temperature_c,
heater_duty), ajusta um modelo de primeira ordem com tempo morto (FOPDT) pelo
método de dois pontos (28,3 % e 63,2 %) e sugere ganhos PI pelo método SIMC
(Skogestad). Com vários arquivos, informa média e desvio-padrão para avaliar a
repetibilidade. Os ganhos sugeridos são PONTO DE PARTIDA: só podem ir para
Calibration.h após validação em simulação e ensaio liberado (#24).

Uso:
    python3 scripts/analyze-thermal.py ensaio1.csv ensaio2.csv [--tc 30]

Unidades do firmware: kp em duty/°C, ki em duty/(°C·s).
"""
import argparse
import csv
import math
import statistics
import sys


def read_step(path):
    times, temps, duties = [], [], []
    with open(path, newline="", encoding="utf-8") as handle:
        for row in csv.DictReader(handle):
            t = float(row["time_s"])
            c = float(row["temperature_c"])
            d = float(row["heater_duty"])
            if not all(math.isfinite(v) for v in (t, c, d)):
                raise ValueError(f"{path}: valor não finito")
            times.append(t)
            temps.append(c)
            duties.append(d)
    if len(times) < 10:
        raise ValueError(f"{path}: amostras insuficientes")
    if any(b <= a for a, b in zip(times, times[1:])):
        raise ValueError(f"{path}: tempo deve ser estritamente crescente")
    return times, temps, duties


def crossing_time(times, values, level):
    """Primeiro instante (interpolado) em que values atinge level."""
    for i in range(1, len(values)):
        if values[i - 1] < level <= values[i]:
            frac = (level - values[i - 1]) / (values[i] - values[i - 1])
            return times[i - 1] + frac * (times[i] - times[i - 1])
    raise ValueError("resposta não atingiu o nível esperado; ensaio curto demais")


def fit_fopdt(times, temps, duties, tail_fraction=0.1):
    """Retorna dict com K (°C/duty), tau (s), L (s), t_step, y0, y_inf."""
    step_index = next((i for i, d in enumerate(duties) if d > duties[0]), None)
    if step_index is None:
        raise ValueError("nenhum degrau de duty encontrado")
    u0, u1 = duties[0], duties[step_index]
    if any(abs(d - u1) > 1e-9 for d in duties[step_index:]):
        raise ValueError("duty deve permanecer constante após o degrau")
    t_step = times[step_index]
    y0 = statistics.fmean(temps[: max(1, step_index)])
    tail = max(3, int(len(temps) * tail_fraction))
    y_inf = statistics.fmean(temps[-tail:])
    delta = y_inf - y0
    if delta <= 0:
        raise ValueError("sem aumento de temperatura após o degrau")
    after_t = times[step_index:]
    after_y = temps[step_index:]
    t28 = crossing_time(after_t, after_y, y0 + 0.283 * delta) - t_step
    t63 = crossing_time(after_t, after_y, y0 + 0.632 * delta) - t_step
    tau = 1.5 * (t63 - t28)
    dead = max(0.0, t63 - tau)
    gain = delta / (u1 - u0)
    # Verificação: o fim do ensaio deve estar em regime (> 4 constantes de tempo).
    settled = (times[-1] - t_step) >= 4 * tau + dead
    return {"K": gain, "tau": tau, "L": dead, "t_step": t_step, "y0": y0, "y_inf": y_inf, "settled": settled}


def simc_pi(model, tc=None):
    """Ganhos PI (SIMC). tc padrão = max(L, 0,1·tau) para robustez."""
    k, tau, dead = model["K"], model["tau"], model["L"]
    if tc is None:
        tc = max(dead, 0.1 * tau)
    kc = tau / (k * (tc + dead))
    ti = min(tau, 4 * (tc + dead))
    return {"kp": kc, "ki": kc / ti, "tc": tc, "ti": ti}


def simulate(model, times):
    """Resposta do modelo ao mesmo degrau, para RMSE do ajuste."""
    out = []
    for t in times:
        dt = t - model["t_step"] - model["L"]
        out.append(model["y0"] if dt <= 0 else model["y0"] + (model["y_inf"] - model["y0"]) * (1 - math.exp(-dt / model["tau"])))
    return out


def analyze(paths, tc=None):
    results = []
    for path in paths:
        times, temps, duties = read_step(path)
        model = fit_fopdt(times, temps, duties)
        fitted = simulate(model, times)
        model["rmse"] = math.sqrt(statistics.fmean((a - b) ** 2 for a, b in zip(temps, fitted)))
        model["path"] = path
        results.append(model)
    summary = {}
    for key in ("K", "tau", "L"):
        values = [r[key] for r in results]
        summary[key] = (statistics.fmean(values), statistics.stdev(values) if len(values) > 1 else 0.0)
    mean_model = {"K": summary["K"][0], "tau": summary["tau"][0], "L": summary["L"][0]}
    return results, summary, simc_pi(mean_model, tc)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("csv", nargs="+")
    parser.add_argument("--tc", type=float, default=None, help="constante de tempo de malha fechada desejada (s)")
    args = parser.parse_args(argv)
    try:
        results, summary, pi = analyze(args.csv, args.tc)
    except (ValueError, KeyError, OSError) as error:
        print(f"erro: {error}", file=sys.stderr)
        return 1
    for r in results:
        flag = "" if r["settled"] else "  [AVISO: ensaio não atingiu regime]"
        print(f"{r['path']}: K={r['K']:.2f} °C/duty tau={r['tau']:.1f} s L={r['L']:.1f} s RMSE={r['rmse']:.2f} °C{flag}")
    print("Repetibilidade (média ± desvio):")
    for key, unit in (("K", "°C/duty"), ("tau", "s"), ("L", "s")):
        mean, sd = summary[key]
        print(f"  {key} = {mean:.3f} ± {sd:.3f} {unit}")
    print("Sugestão PI (SIMC, a validar):")
    print(f"  #define COFFEE_THERMAL_KP {pi['kp']:.4f}f  // duty/°C")
    print(f"  #define COFFEE_THERMAL_KI {pi['ki']:.5f}f  // duty/(°C·s), Ti={pi['ti']:.1f} s, tc={pi['tc']:.1f} s")
    return 0


if __name__ == "__main__":
    sys.exit(main())

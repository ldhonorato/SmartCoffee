#!/usr/bin/env python3
"""Calibração de vazão e volume a frio (issue #26).

CSV com uma linha por medição: duty, duration_s, pulses, mass_g e,
opcionalmente, water_temp_c. O volume de referência vem da massa pesada
(balança) dividida pela densidade da água na temperatura informada.

Saídas:
  - pulses_per_ml: regressão pela origem de pulsos x volume, com incerteza
    padrão e expandida (k=2) e resíduo relativo máximo;
  - curva vazão x duty (reta), vazão com duty 1 e duty mínimo de escoamento;
  - sugestões para Calibration.h (somente após revisão do relatório).

Uso: python3 scripts/calibrate-flow.py medicoes.csv
"""
import argparse
import csv
import math
import statistics
import sys


def water_density_g_ml(temp_c):
    """Densidade da água (g/mL), fórmula de Tanaka et al. (2001), 0–40 °C."""
    t = temp_c
    a1, a2, a3, a4, a5 = -3.983035, 301.797, 522528.9, 69.34881, 0.999974950
    return a5 * (1 - (t + a1) ** 2 * (t + a2) / (a3 * (t + a4)))


def read_rows(path):
    rows = []
    with open(path, newline="", encoding="utf-8") as handle:
        for raw in csv.DictReader(handle):
            temp = float(raw.get("water_temp_c") or 20.0)
            if not 0 <= temp <= 40:
                raise ValueError("water_temp_c fora de 0–40 °C (calibração é a frio)")
            row = {
                "duty": float(raw["duty"]),
                "duration_s": float(raw["duration_s"]),
                "pulses": float(raw["pulses"]),
                "volume_ml": float(raw["mass_g"]) / water_density_g_ml(temp),
            }
            if not all(math.isfinite(v) for v in row.values()) or row["duration_s"] <= 0 or row["volume_ml"] < 0:
                raise ValueError("linha com valores inválidos")
            rows.append(row)
    if len(rows) < 3:
        raise ValueError("são necessárias pelo menos 3 medições")
    return rows


def fit_through_origin(xs, ys):
    """y = k·x; retorna k, erro padrão de k e resíduos."""
    sxx = sum(x * x for x in xs)
    if sxx <= 0:
        raise ValueError("volumes nulos")
    k = sum(x * y for x, y in zip(xs, ys)) / sxx
    residuals = [y - k * x for x, y in zip(xs, ys)]
    dof = len(xs) - 1
    s2 = sum(r * r for r in residuals) / dof if dof > 0 else 0.0
    return k, math.sqrt(s2 / sxx), residuals


def fit_line(xs, ys):
    """y = a·x + b por mínimos quadrados."""
    mx, my = statistics.fmean(xs), statistics.fmean(ys)
    sxx = sum((x - mx) ** 2 for x in xs)
    if sxx <= 0:
        raise ValueError("use pelo menos dois valores distintos de duty")
    a = sum((x - mx) * (y - my) for x, y in zip(xs, ys)) / sxx
    return a, my - a * mx


def calibrate(rows):
    flowing = [r for r in rows if r["volume_ml"] > 0]
    k, k_se, residuals = fit_through_origin([r["volume_ml"] for r in flowing], [r["pulses"] for r in flowing])
    rel = max(abs(res) / r["pulses"] for res, r in zip(residuals, flowing) if r["pulses"] > 0)
    flows = [r["volume_ml"] / r["duration_s"] for r in rows]
    a, b = fit_line([r["duty"] for r in rows], flows)
    return {
        "pulses_per_ml": k,
        "pulses_per_ml_u": k_se,
        "pulses_per_ml_U95": 2 * k_se,
        "max_relative_residual": rel,
        "flow_slope": a,
        "flow_intercept": b,
        "flow_at_full_duty": a + b,
        "min_duty": max(0.0, -b / a) if a > 0 else float("nan"),
        "max_flow_observed": max(flows),
    }


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("csv")
    args = parser.parse_args(argv)
    try:
        result = calibrate(read_rows(args.csv))
    except (ValueError, KeyError, OSError) as error:
        print(f"erro: {error}", file=sys.stderr)
        return 1
    print(f"pulsos/mL = {result['pulses_per_ml']:.4f} (u = {result['pulses_per_ml_u']:.4f}, U95 = {result['pulses_per_ml_U95']:.4f})")
    print(f"maior resíduo relativo = {100 * result['max_relative_residual']:.2f} %")
    print(f"vazão = {result['flow_slope']:.3f}·duty + {result['flow_intercept']:.3f} mL/s")
    print("Sugestões (a aprovar no relatório #26):")
    print(f"  #define COFFEE_FLOW_SENSOR_PULSES_PER_ML {result['pulses_per_ml']:.4f}f")
    print(f"  #define COFFEE_FLOW_SENSOR_MAX_PLAUSIBLE_ML_S {1.5 * result['max_flow_observed']:.2f}f")
    print(f"  #define COFFEE_FLOW_AT_FULL_DUTY_ML_S {result['flow_at_full_duty']:.3f}f")
    print(f"  #define COFFEE_FLOW_MIN_DUTY {result['min_duty']:.3f}f")
    return 0


if __name__ == "__main__":
    sys.exit(main())

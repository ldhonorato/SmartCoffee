#!/usr/bin/env python3
"""Testes das rotinas de caracterização (#25) e calibração (#26) com dados sintéticos."""
import csv
import importlib.util
import math
import os
import random
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))


def load(name, filename):
    spec = importlib.util.spec_from_file_location(name, os.path.join(HERE, filename))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


thermal = load("analyze_thermal", "analyze-thermal.py")
flow = load("calibrate_flow", "calibrate-flow.py")


def write_csv(rows, fields):
    handle = tempfile.NamedTemporaryFile("w", suffix=".csv", delete=False, newline="", encoding="utf-8")
    with handle:
        writer = csv.DictWriter(handle, fieldnames=fields)
        writer.writeheader()
        writer.writerows(rows)
    return handle.name


def step_response(k=60.0, tau=120.0, dead=8.0, y0=25.0, noise=0.0, seed=1):
    rng = random.Random(seed)
    rows = []
    for i in range(0, 1200):
        t = float(i)
        duty = 0.0 if t < 20 else 1.0
        dt = t - 20 - dead
        y = y0 if dt <= 0 else y0 + k * (1 - math.exp(-dt / tau))
        rows.append({"time_s": t, "temperature_c": y + rng.gauss(0, noise), "heater_duty": duty})
    return rows


class ThermalTests(unittest.TestCase):
    def test_recovers_fopdt_parameters(self):
        path = write_csv(step_response(), ["time_s", "temperature_c", "heater_duty"])
        try:
            results, summary, pi = thermal.analyze([path])
        finally:
            os.unlink(path)
        model = results[0]
        self.assertAlmostEqual(model["K"], 60.0, delta=1.0)
        self.assertAlmostEqual(model["tau"], 120.0, delta=6.0)
        self.assertAlmostEqual(model["L"], 8.0, delta=3.0)
        self.assertTrue(model["settled"])
        self.assertLess(model["rmse"], 0.5)
        self.assertGreater(pi["kp"], 0)
        self.assertGreater(pi["ki"], 0)

    def test_repeatability_reports_dispersion(self):
        paths = [write_csv(step_response(k=k, noise=0.05, seed=i), ["time_s", "temperature_c", "heater_duty"])
                 for i, k in enumerate((58.0, 60.0, 62.0))]
        try:
            _, summary, _ = thermal.analyze(paths)
        finally:
            for p in paths:
                os.unlink(p)
        self.assertAlmostEqual(summary["K"][0], 60.0, delta=1.0)
        self.assertGreater(summary["K"][1], 1.0)

    def test_rejects_invalid_input(self):
        rows = step_response()
        rows[5]["temperature_c"] = float("nan")
        path = write_csv(rows, ["time_s", "temperature_c", "heater_duty"])
        try:
            with self.assertRaises(ValueError):
                thermal.analyze([path])
        finally:
            os.unlink(path)
        no_step = [{"time_s": i, "temperature_c": 25, "heater_duty": 0} for i in range(20)]
        path = write_csv(no_step, ["time_s", "temperature_c", "heater_duty"])
        try:
            with self.assertRaises(ValueError):
                thermal.analyze([path])
        finally:
            os.unlink(path)


class FlowTests(unittest.TestCase):
    def test_calibration_constants(self):
        rng = random.Random(3)
        rows = []
        for duty in (0.3, 0.5, 0.7, 1.0):
            for _ in range(3):
                duration = 20.0
                flow_ml_s = 9.0 * duty - 1.0
                volume = flow_ml_s * duration * (1 + rng.gauss(0, 0.005))
                rows.append({"duty": duty, "duration_s": duration, "pulses": round(volume * 5.5),
                             "mass_g": volume * flow.water_density_g_ml(22.0), "water_temp_c": 22.0})
        path = write_csv(rows, ["duty", "duration_s", "pulses", "mass_g", "water_temp_c"])
        try:
            result = flow.calibrate(flow.read_rows(path))
        finally:
            os.unlink(path)
        self.assertAlmostEqual(result["pulses_per_ml"], 5.5, delta=0.05)
        self.assertLess(result["max_relative_residual"], 0.03)
        self.assertAlmostEqual(result["flow_at_full_duty"], 8.0, delta=0.2)
        self.assertAlmostEqual(result["min_duty"], 1.0 / 9.0, delta=0.03)

    def test_density(self):
        self.assertAlmostEqual(flow.water_density_g_ml(4.0), 0.99997, places=4)
        self.assertAlmostEqual(flow.water_density_g_ml(20.0), 0.99820, places=4)

    def test_rejects_hot_water_and_few_rows(self):
        rows = [{"duty": 1, "duration_s": 10, "pulses": 100, "mass_g": 20, "water_temp_c": 80}] * 3
        path = write_csv(rows, ["duty", "duration_s", "pulses", "mass_g", "water_temp_c"])
        try:
            with self.assertRaises(ValueError):
                flow.read_rows(path)
        finally:
            os.unlink(path)


if __name__ == "__main__":
    unittest.main()

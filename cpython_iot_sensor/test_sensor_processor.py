#!/usr/bin/python3
"""Test program for the sensor_processor C extension."""
import time
import sensor_processor as sp


def show(title, func, *args):
    """Call func(*args) and print the result or the exception raised."""
    try:
        print("{:<40} -> {}".format(title, func(*args)))
    except Exception as err:
        print("{:<40} -> {}: {}".format(title, type(err).__name__, err))


data = [10.5, 25.0, 110.0, 35.5]
print("=== Normal use ===")
show("filter_readings(list, 20, 40)", sp.filter_readings, data, 20.0, 40.0)
show("filter_readings(tuple, 20, 40)", sp.filter_readings, tuple(data),
     20.0, 40.0)
show("count_outliers(list, 20, 40)", sp.count_outliers, data, 20.0, 40.0)
show("moving_average([10,20,30,40], 2)", sp.moving_average,
     [10.0, 20.0, 30.0, 40.0], 2)
show("maximum_difference([10,25,40,15])", sp.maximum_difference,
     [10.0, 25.0, 40.0, 15.0])
show("sensor_summary([10,20,30,40])", sp.sensor_summary,
     [10.0, 20.0, 30.0, 40.0])
show("integers are accepted", sp.sensor_summary, [1, 2, 3])
show("boundary values are inclusive", sp.filter_readings,
     [20.0, 40.0, 40.1], 20.0, 40.0)

print("\n=== Empty input ===")
show("filter_readings([])", sp.filter_readings, [], 0.0, 1.0)
show("count_outliers([])", sp.count_outliers, [], 0.0, 1.0)
show("moving_average([], 2)", sp.moving_average, [], 2)
show("maximum_difference([])", sp.maximum_difference, [])
show("sensor_summary([])", sp.sensor_summary, [])

print("\n=== Invalid input ===")
show("data is a string", sp.sensor_summary, "abc")
show("data is a dict", sp.maximum_difference, {1: 2})
show("item is a string", sp.filter_readings, [1.0, "x"], 0.0, 5.0)
show("minimum > maximum", sp.count_outliers, data, 40.0, 20.0)
show("window = 0", sp.moving_average, data, 0)
show("window < 0", sp.moving_average, data, -2)
show("window > len(data)", sp.moving_average, data, 10)
show("window is a float", sp.moving_average, data, 2.5)
show("NaN reading", sp.sensor_summary, [1.0, float("nan")])
show("wrong argument count", sp.filter_readings, data)

print("\n=== Speed: 1,000,000 readings ===")
big = [float(i % 100) for i in range(1000000)]
start = time.perf_counter()
sp.sensor_summary(big)
c_time = time.perf_counter() - start
start = time.perf_counter()
avg = sum(big) / len(big)
{"samples": len(big), "minimum": min(big), "maximum": max(big),
 "average": avg, "above_average": sum(1 for x in big if x > avg)}
py_time = time.perf_counter() - start
print("C extension sensor_summary : {:.4f} s".format(c_time))
print("Pure Python equivalent     : {:.4f} s".format(py_time))

#!/usr/bin/python3
"""Build script for the sensor_processor C extension.

Build:  python3 setup.py build_ext --inplace
"""
from setuptools import setup, Extension

module = Extension(
    "sensor_processor",
    sources=["sensor_processor.c"],
    extra_compile_args=["-O2", "-Wall", "-Wextra"],
)

setup(
    name="sensor_processor",
    version="1.0",
    description="C extension for IoT sensor data filtering and analysis",
    ext_modules=[module],
)

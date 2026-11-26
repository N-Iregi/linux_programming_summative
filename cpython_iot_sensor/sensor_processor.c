/*
 * sensor_processor.c - C extension for IoT sensor data filtering
 *
 * Provides five functions: filter_readings, count_outliers,
 * moving_average, maximum_difference and sensor_summary.
 *
 * How Python objects are read:
 *   Each function receives a list or tuple. We check the type, then read
 *   items with PySequence_Fast_GET_ITEM(). This returns BORROWED
 *   references, so we never Py_DECREF the items we read. Each item is
 *   converted to a C double with PyFloat_AsDouble(), which accepts
 *   floats and ints and raises TypeError for anything else.
 *
 * Memory rule used in this file:
 *   No malloc is used. Data is read straight from the Python object, so
 *   there is nothing to free. The only objects we create are the return
 *   values, and we release them with Py_DECREF if an error happens.
 */
#define PY_SSIZE_T_CLEAN /* configures PyArg_ParseTuple() and Py_BuildValue() to use Py_ssize_t instead of int */
#include <Python.h>
#include <math.h>

/**
 * get_value - read one item of a list or tuple as a C double
 * @seq: list or tuple (already type checked)
 * @i: index of the item
 * @out: where the converted number is stored
 *
 * The item is a borrowed reference, so no Py_DECREF is needed.
 * NaN and infinity are rejected because they break min, max and mean.
 *
 * Return: 0 on success, -1 on error (a Python exception is set)
 */
static int get_value(PyObject *seq, Py_ssize_t i, double *out)
{
	PyObject *item = PySequence_Fast_GET_ITEM(seq, i);
	double value = PyFloat_AsDouble(item);

	/* -1.0 is a valid number, so also check the error flag */
	if (value == -1.0 && PyErr_Occurred())
		return (-1);
	if (!isfinite(value))
	{
		PyErr_SetString(PyExc_ValueError,
				"readings must be finite numbers");
		return (-1);
	}
	*out = value;
	return (0);
}

/**
 * check_data - make sure the argument is a list or tuple
 * @data: object received from Python
 * @size: where the number of readings is stored
 *
 * Return: 0 on success, -1 on error (TypeError is set)
 */
static int check_data(PyObject *data, Py_ssize_t *size)
{
	if (!PyList_Check(data) && !PyTuple_Check(data))
	{
		PyErr_SetString(PyExc_TypeError,
				"data must be a list or a tuple");
		return (-1);
	}
	*size = PySequence_Fast_GET_SIZE(data);
	return (0);
}

/**
 * check_range - validate the minimum and maximum arguments
 * @min: lower limit
 * @max: upper limit
 *
 * Return: 0 if the range is valid, -1 on error (ValueError is set)
 */
static int check_range(double min, double max)
{
	/* a NaN is never equal to itself, so this test detects NaN */
	if (min != min || max != max)
	{
		PyErr_SetString(PyExc_ValueError, "range cannot be NaN");
		return (-1);
	}
	if (min > max)
	{
		PyErr_SetString(PyExc_ValueError,
				"minimum must not be greater than maximum");
		return (-1);
	}
	return (0);
}

/**
 * filter_readings - keep readings inside [minimum, maximum]
 * @self: module object (unused)
 * @args: (data, minimum, maximum)
 *
 * Time complexity: O(n), one pass over the data.
 * An empty input returns an empty list.
 *
 * Return: new list of floats, or NULL on error
 */
static PyObject *filter_readings(PyObject *self, PyObject *args)
{
	PyObject *data, *result, *num;
	double min, max, value;
	Py_ssize_t i, size;

	(void)self;
	if (!PyArg_ParseTuple(args, "Odd", &data, &min, &max))
		return (NULL);
	if (check_data(data, &size) < 0 || check_range(min, max) < 0)
		return (NULL);
	result = PyList_New(0);
	if (result == NULL)
		return (NULL);
	for (i = 0; i < size; i++)
	{
		if (get_value(data, i, &value) < 0)
			goto fail;
		if (value < min || value > max)
			continue;
		num = PyFloat_FromDouble(value);
		/* PyList_Append adds its own reference, so we release ours */
		if (num == NULL || PyList_Append(result, num) < 0)
		{
			Py_XDECREF(num);
			goto fail;
		}
		Py_DECREF(num);
	}
	return (result);
fail:
	Py_DECREF(result);
	return (NULL);
}

/**
 * count_outliers - count readings outside [minimum, maximum]
 * @self: module object (unused)
 * @args: (data, minimum, maximum)
 *
 * Time complexity: O(n), one pass over the data.
 * An empty input returns 0.
 *
 * Return: Python int, or NULL on error
 */
static PyObject *count_outliers(PyObject *self, PyObject *args)
{
	PyObject *data;
	double min, max, value;
	Py_ssize_t i, size, count = 0;

	(void)self;
	if (!PyArg_ParseTuple(args, "Odd", &data, &min, &max))
		return (NULL);
	if (check_data(data, &size) < 0 || check_range(min, max) < 0)
		return (NULL);
	for (i = 0; i < size; i++)
	{
		if (get_value(data, i, &value) < 0)
			return (NULL);
		if (value < min || value > max)
			count++;
	}
	return (PyLong_FromSsize_t(count));
}

/**
 * moving_average - average of each group of `window` readings
 * @self: module object (unused)
 * @args: (data, window)
 *
 * Formula: avg[k] = (x[k] + x[k+1] + ... + x[k + window - 1]) / window
 * Sliding window: when the window moves one step, we add the new
 * reading and subtract the oldest one, instead of adding the whole
 * window again. Result length = size - window + 1.
 *
 * Time complexity: O(n)..
 * Accuracy note: repeated add/subtract can build up tiny rounding
 * errors on very long inputs.
 *
 * Return: new list of floats, or NULL on error
 */
static PyObject *moving_average(PyObject *self, PyObject *args)
{
	PyObject *data, *result, *num;
	Py_ssize_t window, i, size;
	double sum = 0.0, newest, oldest;

	(void)self;
	if (!PyArg_ParseTuple(args, "On", &data, &window))
		return (NULL);
	if (check_data(data, &size) < 0)
		return (NULL);
	if (size == 0 || window < 1 || window > size)
	{
		PyErr_SetString(PyExc_ValueError,
				"window must be between 1 and len(data)");
		return (NULL);
	}
	for (i = 0; i < window; i++)
	{
		if (get_value(data, i, &newest) < 0)
			return (NULL);
		sum += newest;
	}
	result = PyList_New(size - window + 1);
	if (result == NULL)
		return (NULL);
	for (i = window - 1; i < size; i++)
	{
		if (i >= window)
		{
			if (get_value(data, i, &newest) < 0 ||
			    get_value(data, i - window, &oldest) < 0)
				goto fail;
			sum += newest - oldest;
		}
		num = PyFloat_FromDouble(sum / (double)window);
		if (num == NULL)
			goto fail;
		/* PyList_SET_ITEM steals the reference, so no Py_DECREF */
		PyList_SET_ITEM(result, i - window + 1, num);
	}
	return (result);
fail:
	Py_DECREF(result);
	return (NULL);
}

/**
 * maximum_difference - largest reading minus smallest reading
 * @self: module object (unused)
 * @args: (data,)
 *
 * Formula: difference = max(x) - min(x)
 * Time complexity: O(n), min and max are found in the same pass.
 * An empty input raises ValueError (there is no max or min).
 *
 * Return: Python float, or NULL on error
 */
static PyObject *maximum_difference(PyObject *self, PyObject *args)
{
	PyObject *data;
	double value, min = 0.0, max = 0.0;
	Py_ssize_t i, size;

	(void)self;
	if (!PyArg_ParseTuple(args, "O", &data))
		return (NULL);
	if (check_data(data, &size) < 0)
		return (NULL);
	if (size == 0)
	{
		PyErr_SetString(PyExc_ValueError, "data must not be empty");
		return (NULL);
	}
	for (i = 0; i < size; i++)
	{
		if (get_value(data, i, &value) < 0)
			return (NULL);
		/* the first reading starts both min and max */
		if (i == 0 || value < min)
			min = value;
		if (i == 0 || value > max)
			max = value;
	}
	return (PyFloat_FromDouble(max - min));
}

/**
 * sensor_summary - basic statistics of the readings
 * @self: module object (unused)
 * @args: (data,)
 *
 * Formula: average = (x[0] + ... + x[n-1]) / n
 * Pass 1 finds min, max and sum. Pass 2 counts readings above the
 * average, because the average is only known after pass 1.
 *
 * Time complexity: O(n) (two passes, so about 2n steps).
 * An empty input raises ValueError (the mean would divide by zero).
 *
 * Return: dict with samples, minimum, maximum, average and
 * above_average, or NULL on error
 */
static PyObject *sensor_summary(PyObject *self, PyObject *args)
{
	PyObject *data;
	double value, min = 0.0, max = 0.0, avg, sum = 0.0;
	Py_ssize_t i, size, above = 0;

	(void)self;
	if (!PyArg_ParseTuple(args, "O", &data) || check_data(data, &size) < 0)
		return (NULL);
	if (size == 0)
	{
		PyErr_SetString(PyExc_ValueError, "data must not be empty");
		return (NULL);
	}
	for (i = 0; i < size; i++)
	{
		if (get_value(data, i, &value) < 0)
			return (NULL);
		sum += value;
		if (i == 0 || value < min)
			min = value;
		if (i == 0 || value > max)
			max = value;
	}
	avg = sum / (double)size;
	for (i = 0; i < size; i++)
	{
		if (get_value(data, i, &value) < 0)
			return (NULL);
		if (value > avg)
			above++;
	}
	/* Py_BuildValue creates the dict and manages the references */
	return (Py_BuildValue("{s:n,s:d,s:d,s:d,s:n}", "samples", size,
			      "minimum", min, "maximum", max,
			      "average", avg, "above_average", above));
}

/* Method table: lists the functions Python can call */
static PyMethodDef sensor_methods[] = {
	{"filter_readings", filter_readings, METH_VARARGS,
	 "filter_readings(data, minimum, maximum) -> list\n"
	 "Keep readings inside the inclusive range."},
	{"count_outliers", count_outliers, METH_VARARGS,
	 "count_outliers(data, minimum, maximum) -> int\n"
	 "Count readings outside the inclusive range."},
	{"moving_average", moving_average, METH_VARARGS,
	 "moving_average(data, window) -> list\n"
	 "Moving average using the given window size."},
	{"maximum_difference", maximum_difference, METH_VARARGS,
	 "maximum_difference(data) -> float\n"
	 "Maximum reading minus minimum reading."},
	{"sensor_summary", sensor_summary, METH_VARARGS,
	 "sensor_summary(data) -> dict\n"
	 "Samples, minimum, maximum, average, above_average."},
	{NULL, NULL, 0, NULL}
};

/* Module definition */
static struct PyModuleDef sensor_module = {
	PyModuleDef_HEAD_INIT,
	"sensor_processor",
	"Fast filtering and statistics for IoT sensor readings.",
	-1,
	sensor_methods,
	NULL,
	NULL,
	NULL,
	NULL
};

/**
 * PyInit_sensor_processor - module initialization function
 *
 * Python calls this once, when "import sensor_processor" runs.
 *
 * Return: the new module object, or NULL on error
 */
PyMODINIT_FUNC PyInit_sensor_processor(void)
{
	return (PyModule_Create(&sensor_module));
}

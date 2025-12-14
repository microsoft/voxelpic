#define PY_SSIZE_T_CLEAN
#define NPY_NO_DEPRECATED_API NPY_1_7_API_VERSION
#include <Python.h>
#include <numpy/arrayobject.h>
#include "voxelpic.h"

typedef struct voxelpic_state
{
  voxelpicOcTree *octree;
  voxelpicLevel *level;
} VPICState;

static PyObject *encode(PyObject *module, PyObject *args, PyObject *keywds)
{
  PyObject *positions_array_obj;
  PyObject *colors_array_obj;
  int depth = 9;
  PyObject *image_array_obj = Py_None;
  static char *kwlist[] = {"depth", "out_image", NULL};

  // Parse the Python argument to get the NumPy array object
  if (!PyArg_ParseTupleAndKeywords(args, keywds, "OO|iO", kwlist, &positions_array_obj, &colors_array_obj, &depth, &image_array_obj))
  {
    return NULL;
  }

  PyArrayObject *positions_array = (PyArrayObject *)PyArray_FROM_OTF(positions_array_obj, NPY_FLOAT32, NPY_ARRAY_C_CONTIGUOUS);
  if (positions_array == NULL)
  {
    return NULL;
  }

  if (PyArray_NDIM(positions_array) != 2)
  {
    Py_DECREF(positions_array);
    PyErr_SetString(PyExc_ValueError, "Invalid positions array: ndim != 2");
    return NULL;
  }

  if (PyArray_DIM(positions_array, 1) != 4)
  {
    Py_DECREF(positions_array);
    PyErr_SetString(PyExc_ValueError, "Invalid position array: positions must be Nx4");
    return NULL;
  }

  PyArrayObject *colors_array = (PyArrayObject *)PyArray_FROM_OTF(colors_array_obj, NPY_UINT8, NPY_ARRAY_C_CONTIGUOUS);
  if (colors_array == NULL)
  {
    return NULL;
  }

  if (PyArray_NDIM(colors_array) != 2)
  {
    Py_DECREF(positions_array);
    Py_DECREF(colors_array);
    PyErr_SetString(PyExc_ValueError, "Invalid colors array: ndim != 2");
    return NULL;
  }

  if (PyArray_DIM(colors_array, 1) != 4)
  {
    Py_DECREF(positions_array);
    Py_DECREF(colors_array);
    PyErr_SetString(PyExc_ValueError, "Invalid position array: colors must be Nx4");
    return NULL;
  }

  if (PyArray_DIM(positions_array, 0) != PyArray_DIM(colors_array, 0))
  {
    Py_DECREF(positions_array);
    Py_DECREF(colors_array);
    PyErr_SetString(PyExc_ValueError, "Dimension mismatch: len(positions) != len(colors");
    return NULL;
  }

  voxelpicPointCloud cloud;
  cloud.size = PyArray_DIM(positions_array, 0);
  cloud.capacity = cloud.size;
  cloud.colors = (voxelpicColor *)PyArray_DATA(colors_array);
  cloud.positions = (voxelpicVec4 *)PyArray_Data(positions_array);

  VPICState *state = (VPICState *)PyModule_GetState(module);

  voxelpicEnum rc = voxelpicOcTreeBuild(state->octree, &cloud);
  Py_DECREF(positions_array);
  Py_DECREF(colors_array);

  if (rc)
  {
    PyErr_SetString(PyExc_RuntimeError, voxelpicError(rc));
    return NULL;
  }

  voxelpicLevel *level = NULL;
  rc = voxelpicOcTreeLevel(state->octree, depth, &level);
  if (rc)
  {
    PyErr_SetString(PyExc_RuntimeError, voxelpicError(rc));
    return NULL;
  }

  size_t width, height;
  rc = voxelpicLevelImageSize(level, &width, &height);
  if (rc)
  {
    PyErr_SetString(PyExc_RuntimeError, voxelpicError(rc));
    return NULL;
  }

  PyArrayObject *image_array = NULL;
  if (Py_IsNone(image_array_obj))
  {
    npy_intp image_dims[3];
    image_dims[0] = (npy_intp)height;
    image_dims[1] = (npy_intp)width;
    image_dims[2] = 4;

    PyArray_Descr *descr = PyArray_DescrFromType(NPY_UINT8);
    if (!descr)
    {
      PyErr_SetString(PyExc_ValueError, "Could not get descriptor for NPY_UINT8");
      return NULL;
    }
    image_array = (PyArrayObject *)PyArray_NewFromDescr(&PyArray_Type, descr, 2, image_dims, NULL, NULL, 0, NULL);
  }
  else
  {
    image_array = (PyArrayObject *)PyArray_FROM_OTF(image_array_obj, NPY_UINT8, NPY_ARRAY_C_CONTIGUOUS);
    if (image_array == NULL)
    {
      return NULL;
    }

    if (PyArray_NDIM(image_array) != 3)
    {
      PyErr_SetString(PyExc_ValueError, "Invalid output image: must be Height x Width x 4");
      return NULL;
    }

    if (PyArray_DIM(image_array, 0) != (npy_intp)height)
    {
      PyErr_Format(PyExc_ValueError, "Invalid output image: dim 0 != %zu", height);
      return NULL;
    }

    if (PyArray_DIM(image_array, 1) != (npy_intp)width)
    {
      PyErr_Format(PyExc_ValueError, "Invalid output image: dim 1 != %zu", width);
      return NULL;
    }

    if (PyArray_DIM(image_array, 2) != 4)
    {
      PyErr_SetString(PyExc_ValueError, "Invalid output image: dim 2 != 4");
      return NULL;
    }
  }

  voxelpicImage image;
  image.width = width;
  image.height = height;
  image.pixels = (voxelpicColor *)PyArray_Data(image_array);

  rc = voxelpicLevelEncode(level, &image);

  if (rc)
  {
    PyErr_SetString(PyExc_RuntimeError, voxelpicError(rc));
    return NULL;
  }

  return image_array;
}

static PyObject *decode(PyObject *module, PyObject *args, PyObject *keywds)
{
  PyObject *image_array_obj;
  PyObject *positions_array_obj = Py_None;
  PyObject *colors_array_obj = Py_None;
  static char *kwlist[] = {"out_positions", "out_colors", NULL};

  Py_RETURN_NONE;
}

static PyMethodDef voxelpic_methods[] = {
    {"encode", (PyCFunction)(void (*)(void))encode, METH_VARARGS | METH_KEYWORDS, "encode"},
    {"decode", (PyCFunction)(void (*)(void))decode, METH_VARARGS | METH_KEYWORDS, "decode"},
    {NULL} /* Sentinel */
};

static int voxelpic_exec(PyObject *module)
{
  VPICState *state = (VPICState *)PyModule_GetState(module);
  state->octree = voxelpicOcTreeNew(1, 10);
  if (state->octree == NULL)
  {
    return -1;
  }

  state->level = voxelpicLevelNew(0);
  if (state->level == NULL)
  {
    voxelpicOcTreeFree(state->octree);
    return -1;
  }

  import_array();
  return 0;
}

void voxelpic_free(PyObject *module)
{
  VPICState *state = (VPICState *)PyModule_GetState(module);
  voxelpicOcTreeFree(state->octree);
  voxelpicLeveFree(state->level);
}

#ifdef Py_mod_exec
static PyModuleDef_Slot voxelpic_slots[] = {
    {Py_mod_exec, (void *)voxelpic_exec},
#if PY_VERSION_HEX >= 0x030C0000
    {Py_mod_multiple_interpreters, Py_MOD_PER_INTERPRETER_GIL_SUPPORTED},
#endif
    {0, NULL},
};
#endif

static PyModuleDef voxelpicmoduledef = {
    PyModuleDef_HEAD_INIT,
    .m_name = "voxelpic",
    .m_doc = "voxelpic is a Python module which transcodes point clouds to and from images",
    .m_methods = voxelpic_methods,
    .m_free = (freefunc)voxelpic_free,
#ifdef Py_mod_exec
    .m_slots = voxelpic_slots,
#endif
    .m_size = sizeof(VPICState)};

PyMODINIT_FUNC PyInit_voxelpic(void)
{
#ifdef Py_mod_exec
  return PyModuleDef_Init(&voxelpicmoduledef);
#else
  PyObject *module;
  module = PyModule_Create(&voxelpicmoduledef);
  if (module == NULL)
    return NULL;

  if (voxelpic_exec(module) != 0)
  {
    Py_DECREF(module);
    return NULL;
  }

  return module;
#endif
}
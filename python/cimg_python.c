#define PY_SSIZE_T_CLEAN

#include <python3.14/Python.h>
#include <stdlib.h>
#include <numpy/arrayobject.h>

#include "../src/cimg.h"
#include "../src/cimgb.h"
#include "../src/cimgb_compress.h"
#include "../src/cimg_compress.h"

static PyObject *cimg_ucrt64_handle = NULL;

typedef struct {
    PyObject_HEAD
    CIMGImage *image;
    char *filename;
} CIMGObject;

typedef struct {
    PyObject_HEAD
    CIMGImage *image;
    char *filename;
} CIMGBObject;

static CIMGImage *cimgb_load_image(
    const char *filename
)
{
    cimg_data data = {0};

    if (!cimgb_decode(filename, &data)) {
        return NULL;
    }

    if (!data.data || data.size < 8) {
        free(data.data);
        return NULL;
    }

    uint32_t width =
        ((uint32_t)data.data[0] << 24) |
        ((uint32_t)data.data[1] << 16) |
        ((uint32_t)data.data[2] << 8) |
        (uint32_t)data.data[3];

    uint32_t height =
        ((uint32_t)data.data[4] << 24) |
        ((uint32_t)data.data[5] << 16) |
        ((uint32_t)data.data[6] << 8) |
        (uint32_t)data.data[7];

    if (width == 0 || height == 0) {
        free(data.data);
        return NULL;
    }

    cimg_data compressed = {
        .data = data.data + 8,
        .size = data.size - 8
    };

    CIMGImage *image =
        cimg_decompress(
            &compressed,
            width,
            height
        );

    free(data.data);

    return image;
}

static void cimg_dealloc(
    CIMGObject *self
)
{
    if (self->image) {
        cimg_free(self->image);
        self->image = NULL;
    }

    free(self->filename);
    self->filename = NULL;

    Py_TYPE(self)->tp_free(
        (PyObject *)self
    );
}

static void cimgb_dealloc(
    CIMGBObject *self
)
{
    if (self->image) {
        cimg_free(self->image);
        self->image = NULL;
    }

    free(self->filename);
    self->filename = NULL;

    Py_TYPE(self)->tp_free(
        (PyObject *)self
    );
}

static PyObject *cimg_new(
    PyTypeObject *type,
    PyObject *args,
    PyObject *kwargs
)
{
    CIMGObject *self =
        (CIMGObject *)type->tp_alloc(
            type,
            0
        );

    if (!self) {
        return NULL;
    }

    self->image = NULL;
    self->filename = NULL;

    return (PyObject *)self;
}

static PyObject *cimgb_new(
    PyTypeObject *type,
    PyObject *args,
    PyObject *kwargs
)
{
    CIMGBObject *self =
        (CIMGBObject *)type->tp_alloc(
            type,
            0
        );

    if (!self) {
        return NULL;
    }

    self->image = NULL;
    self->filename = NULL;

    return (PyObject *)self;
}

static int cimg_init(
    CIMGObject *self,
    PyObject *args,
    PyObject *kwargs
)
{
    const char *filename;

    if (!PyArg_ParseTuple(
            args,
            "s",
            &filename
        )) {

        return -1;
    }

    if (self->image) {
        cimg_free(self->image);
        self->image = NULL;
    }

    free(self->filename);
    self->filename = NULL;

    self->image =
        cimg_read(filename);

    if (!self->image) {
        PyErr_SetString(
            PyExc_OSError,
            "failed to read CIMG file"
        );

        return -1;
    }

    self->filename =
        _strdup(filename);

    if (!self->filename) {
        cimg_free(self->image);
        self->image = NULL;
        PyErr_NoMemory();
        return -1;
    }

    return 0;
}

static int cimgb_init(
    CIMGBObject *self,
    PyObject *args,
    PyObject *kwargs
)
{
    const char *filename;

    if (!PyArg_ParseTuple(
            args,
            "s",
            &filename
        )) {

        return -1;
    }

    if (self->image) {
        cimg_free(self->image);
        self->image = NULL;
    }

    free(self->filename);
    self->filename = NULL;

    self->filename =
        _strdup(filename);

    if (!self->filename) {
        PyErr_NoMemory();
        return -1;
    }

    self->image =
        cimgb_load_image(filename);

    if (!self->image) {
        free(self->filename);
        self->filename = NULL;

        PyErr_SetString(
            PyExc_OSError,
            "failed to read CIMGB file"
        );

        return -1;
    }

    return 0;
}

static PyObject *cimg_width(
    CIMGObject *self,
    void *closure
)
{
    if (!self->image) {
        return PyLong_FromLong(0);
    }

    return PyLong_FromUnsignedLong(
        self->image->width
    );
}

static PyObject *cimg_height(
    CIMGObject *self,
    void *closure
)
{
    if (!self->image) {
        return PyLong_FromLong(0);
    }

    return PyLong_FromUnsignedLong(
        self->image->height
    );
}

static PyObject *cimg_type(
    CIMGObject *self,
    void *closure
)
{
    return PyUnicode_FromString("u");
}

static PyObject *cimg_pixel_arr(
    CIMGObject *self,
    void *closure
)
{
    if (!self->image || !self->image->pixels) {
        Py_RETURN_NONE;
    }

    npy_intp dimensions[3] = {
        (npy_intp)self->image->height,
        (npy_intp)self->image->width,
        3
    };

    PyObject *array =
        PyArray_SimpleNewFromData(
            3,
            dimensions,
            NPY_UINT8,
            self->image->pixels
        );

    if (!array) {
        return NULL;
    }

    Py_INCREF(self);

    PyArray_SetBaseObject(
        (PyArrayObject *)array,
        (PyObject *)self
    );

    return array;
}

static PyObject *cimg_filename(
    CIMGObject *self,
    void *closure
)
{
    if (!self->filename) {
        Py_RETURN_NONE;
    }

    return PyUnicode_FromString(
        self->filename
    );
}

static PyObject *cimgb_width(
    CIMGBObject *self,
    void *closure
)
{
    if (!self->image) {
        return PyLong_FromLong(0);
    }

    return PyLong_FromUnsignedLong(
        self->image->width
    );
}

static PyObject *cimgb_height(
    CIMGBObject *self,
    void *closure
)
{
    if (!self->image) {
        return PyLong_FromLong(0);
    }

    return PyLong_FromUnsignedLong(
        self->image->height
    );
}

static PyObject *cimgb_type(
    CIMGBObject *self,
    void *closure
)
{
    return PyUnicode_FromString("b");
}

static PyObject *cimgb_pixel_arr(
    CIMGBObject *self,
    void *closure
)
{
    if (!self->image || !self->image->pixels) {
        Py_RETURN_NONE;
    }

    npy_intp dimensions[3] = {
        (npy_intp)self->image->height,
        (npy_intp)self->image->width,
        3
    };

    PyObject *array =
        PyArray_SimpleNewFromData(
            3,
            dimensions,
            NPY_UINT8,
            self->image->pixels
        );

    if (!array) {
        return NULL;
    }

    Py_INCREF(self);

    PyArray_SetBaseObject(
        (PyArrayObject *)array,
        (PyObject *)self
    );

    return array;
}

static PyObject *cimgb_filename(
    CIMGBObject *self,
    void *closure
)
{
    if (!self->filename) {
        Py_RETURN_NONE;
    }

    return PyUnicode_FromString(
        self->filename
    );
}

static PyGetSetDef cimg_getset[] = {
    {
        "width",
        (getter)cimg_width,
        NULL,
        "image width",
        NULL
    },

    {
        "height",
        (getter)cimg_height,
        NULL,
        "image height",
        NULL
    },

    {
        "type",
        (getter)cimg_type,
        NULL,
        "image type",
        NULL
    },

    {
        "pixel_arr",
        (getter)cimg_pixel_arr,
        NULL,
        "image pixel array",
        NULL
    },
    {
        "filename",
        (getter)cimg_filename,
        NULL,
        "image filename",
        NULL
    },

    {NULL}
};

static PyGetSetDef cimgb_getset[] = {
    {
        "width",
        (getter)cimgb_width,
        NULL,
        "image width",
        NULL
    },

    {
        "height",
        (getter)cimgb_height,
        NULL,
        "image height",
        NULL
    },

    {
        "type",
        (getter)cimgb_type,
        NULL,
        "image type",
        NULL
    },

    {
        "filename",
        (getter)cimgb_filename,
        NULL,
        "image filename",
        NULL
    },

    {
        "pixel_arr",
        (getter)cimgb_pixel_arr,
        NULL,
        "image pixel array",
        NULL
    },

    {NULL}
};

static PyObject *cimg_pyg(PyObject *self, PyObject *args)
{
    PyObject *image;

    if (!PyArg_ParseTuple(args, "O", &image)) {
        return NULL;
    }

    PyObject *pixel_arr =
        PyObject_GetAttrString(image, "pixel_arr");

    if (!pixel_arr) {
        return NULL;
    }

    PyObject *pygame =
        PyImport_ImportModule("pygame.surfarray");

    if (!pygame) {
        Py_DECREF(pixel_arr);
        return NULL;
    }

    PyObject *axes = Py_BuildValue("(iii)", 1, 0, 2);

    if (!axes) {
        Py_DECREF(pygame);
        Py_DECREF(pixel_arr);
        return NULL;
    }

    PyObject *transposed = PyObject_CallMethod(
        pixel_arr,
        "transpose",
        "O",
        axes
    );

    Py_DECREF(axes);

    if (!transposed) {
        Py_DECREF(pygame);
        Py_DECREF(pixel_arr);
        return NULL;
    }

    PyObject *result =
        PyObject_CallMethod(
            pygame,
            "make_surface",
            "O",
            transposed
        );

    Py_DECREF(transposed);
    Py_DECREF(pygame);
    Py_DECREF(pixel_arr);

    return result;
}

static PyObject *cimg_pil(PyObject *self, PyObject *args)
{
    PyObject *image;

    if (!PyArg_ParseTuple(args, "O", &image)) {
        return NULL;
    }

    PyObject *pixel_arr =
        PyObject_GetAttrString(image, "pixel_arr");

    if (!pixel_arr) {
        return NULL;
    }

    PyObject *pil =
        PyImport_ImportModule("PIL.Image");

    if (!pil) {
        Py_DECREF(pixel_arr);
        return NULL;
    }

    PyObject *result =
        PyObject_CallMethod(
            pil,
            "fromarray",
            "O",
            pixel_arr
        );

    Py_DECREF(pil);
    Py_DECREF(pixel_arr);

    return result;
}

static PyObject *cimg_csv(PyObject *self, PyObject *args)
{
    PyObject *image;

    if (!PyArg_ParseTuple(args, "O", &image)) {
        return NULL;
    }

    PyObject *pixel_arr =
        PyObject_GetAttrString(image, "pixel_arr");

    if (!pixel_arr) {
        return NULL;
    }

    PyObject *shape =
        PyObject_GetAttrString(pixel_arr, "shape");

    if (!shape) {
        Py_DECREF(pixel_arr);
        return NULL;
    }

    PyObject *height_obj =
        PySequence_GetItem(shape, 0);

    PyObject *width_obj =
        PySequence_GetItem(shape, 1);

    Py_DECREF(shape);

    if (!height_obj || !width_obj) {
        Py_XDECREF(height_obj);
        Py_XDECREF(width_obj);
        Py_DECREF(pixel_arr);
        return NULL;
    }

    Py_ssize_t height =
        PyLong_AsSsize_t(height_obj);

    Py_ssize_t width =
        PyLong_AsSsize_t(width_obj);

    Py_DECREF(height_obj);
    Py_DECREF(width_obj);

    if (PyErr_Occurred()) {
        Py_DECREF(pixel_arr);
        return NULL;
    }

    PyObject *result =
        PyUnicode_FromString("");

    if (!result) {
        Py_DECREF(pixel_arr);
        return NULL;
    }

    for (Py_ssize_t y = 0; y < height; y++) {
        for (Py_ssize_t x = 0; x < width; x++) {
            PyObject *coord =
                Py_BuildValue("(nn)", y, x);

            if (!coord) {
                Py_DECREF(result);
                Py_DECREF(pixel_arr);
                return NULL;
            }

            PyObject *pixel =
                PyObject_GetItem(
                    pixel_arr,
                    coord
                );

            Py_DECREF(coord);

            if (!pixel) {
                Py_DECREF(result);
                Py_DECREF(pixel_arr);
                return NULL;
            }

            PyObject *line =
                PyObject_Repr(pixel);

            Py_DECREF(pixel);

            if (!line) {
                Py_DECREF(result);
                Py_DECREF(pixel_arr);
                return NULL;
            }

            PyObject *new_result =
                PyUnicode_Concat(result, line);

            Py_DECREF(result);
            Py_DECREF(line);

            if (!new_result) {
                Py_DECREF(pixel_arr);
                return NULL;
            }

            result = new_result;

            if (x + 1 < width) {
                PyObject *comma =
                    PyUnicode_FromString(",");

                if (!comma) {
                    Py_DECREF(result);
                    Py_DECREF(pixel_arr);
                    return NULL;
                }

                new_result =
                    PyUnicode_Concat(
                        result,
                        comma
                    );

                Py_DECREF(comma);
                Py_DECREF(result);

                if (!new_result) {
                    Py_DECREF(pixel_arr);
                    return NULL;
                }

                result = new_result;
            }
        }

        if (y + 1 < height) {
            PyObject *newline =
                PyUnicode_FromString("\n");

            if (!newline) {
                Py_DECREF(result);
                Py_DECREF(pixel_arr);
                return NULL;
            }

            PyObject *new_result =
                PyUnicode_Concat(
                    result,
                    newline
                );

            Py_DECREF(newline);
            Py_DECREF(result);

            if (!new_result) {
                Py_DECREF(pixel_arr);
                return NULL;
            }

            result = new_result;
        }
    }

    Py_DECREF(pixel_arr);

    return result;
}

static void cimg_add_ucrt64_dll_directory(void)
{
    PyObject *os_module;
    PyObject *add_dll_directory;
    PyObject *path;
    PyObject *result;

    os_module = PyImport_ImportModule("os");
    if (!os_module) {
        PyErr_Clear();
        return;
    }

    add_dll_directory =
        PyObject_GetAttrString(
            os_module,
            "add_dll_directory"
        );

    if (!add_dll_directory) {
        PyErr_Clear();
        Py_DECREF(os_module);
        return;
    }

    path =
        PyUnicode_FromString(
            "C:\\msys64\\ucrt64\\bin"
        );

    if (!path) {
        Py_DECREF(add_dll_directory);
        Py_DECREF(os_module);
        return;
    }

    result =
        PyObject_CallOneArg(
            add_dll_directory,
            path
        );

    if (!result) {
        PyErr_Clear();
    } else {
        /*
         * Keep the returned os._AddedDllDirectory
         * alive for the lifetime of the process.
         */
        cimg_ucrt64_handle = result;
    }

    Py_DECREF(path);
    Py_DECREF(add_dll_directory);
    Py_DECREF(os_module);
}

static PyObject *cimg_uni(
    CIMGObject *self,
    PyObject *args
)
{
    if (!self->filename) {
        PyErr_SetString(
            PyExc_OSError,
            "image filename is not available"
        );

        return NULL;
    }

    cimg_data data =
        cimg_read_data(
            self->filename
        );

    if (!data.data) {
        PyErr_SetString(
            PyExc_OSError,
            "failed to read CIMG data"
        );

        return NULL;
    }

    PyObject *result =
        PyUnicode_FromKindAndData(
            PyUnicode_4BYTE_KIND,
            data.data,
            data.size
        );

    cimg_data_free(&data);

    return result;
}

static PyObject *cimgb_bytes(
    CIMGBObject *self,
    PyObject *args
)
{
    if (!self->filename) {
        PyErr_SetString(
            PyExc_OSError,
            "image filename is not available"
        );

        return NULL;
    }

    FILE *file = fopen(
        self->filename,
        "rb"
    );

    if (!file) {
        PyErr_SetString(
            PyExc_OSError,
            "failed to open CIMGB file"
        );

        return NULL;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        PyErr_SetString(
            PyExc_OSError,
            "failed to seek CIMGB file"
        );
        return NULL;
    }

    long file_size = ftell(file);

    if (file_size < 0) {
        fclose(file);
        PyErr_SetString(
            PyExc_OSError,
            "failed to determine CIMGB file size"
        );
        return NULL;
    }

    if (fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        PyErr_SetString(
            PyExc_OSError,
            "failed to seek CIMGB file"
        );
        return NULL;
    }

    PyObject *result =
        PyBytes_FromStringAndSize(
            NULL,
            (Py_ssize_t)file_size
        );

    if (!result) {
        fclose(file);
        return NULL;
    }

    if (file_size > 0) {
        if (fread(
                PyBytes_AS_STRING(result),
                1,
                (size_t)file_size,
                file
            ) != (size_t)file_size) {

            fclose(file);
            Py_DECREF(result);

            PyErr_SetString(
                PyExc_OSError,
                "failed to read CIMGB file"
            );

            return NULL;
        }
    }

    fclose(file);

    return result;
}

static PyMethodDef cimg_methods[] = {
    {
        "uni",
        (PyCFunction)cimg_uni,
        METH_NOARGS,
        "return CIMG Unicode data"
    },

    {NULL}
};

static PyMethodDef cimgb_methods[] = {
    {
        "bytes",
        (PyCFunction)cimgb_bytes,
        METH_NOARGS,
        "return binary CIMGB data"
    },

    {NULL}
};

static PyMethodDef cimg_module_methods[] = {
    {
        "pyg",
        cimg_pyg,
        METH_VARARGS,
        "convert an image to a pygame Surface"
    },

    {
        "pil",
        cimg_pil,
        METH_VARARGS,
        "convert an image to a Pillow image"
    },

    {
        "csv",
        cimg_csv,
        METH_VARARGS,
        "convert an image to CSV"
    },

    {NULL, NULL, 0, NULL}
};

static PyTypeObject CIMGType = {
    PyVarObject_HEAD_INIT(NULL, 0)

    .tp_name = "cimg.cimg",
    .tp_doc = "CIMG image",
    .tp_basicsize = sizeof(CIMGObject),
    .tp_flags = Py_TPFLAGS_DEFAULT,

    .tp_new = cimg_new,
    .tp_init = (initproc)cimg_init,
    .tp_dealloc = (destructor)cimg_dealloc,

    .tp_getset = cimg_getset,
    .tp_methods = cimg_methods
};

static PyTypeObject CIMGBType = {
    PyVarObject_HEAD_INIT(NULL, 0)

    .tp_name = "cimg.cimgb",
    .tp_doc = "CIMGB image",
    .tp_basicsize = sizeof(CIMGBObject),
    .tp_flags = Py_TPFLAGS_DEFAULT,

    .tp_new = cimgb_new,
    .tp_init = (initproc)cimgb_init,
    .tp_dealloc = (destructor)cimgb_dealloc,

    .tp_getset = cimgb_getset,
    .tp_methods = cimgb_methods
};

static struct PyModuleDef cimg_module = {
    PyModuleDef_HEAD_INIT,
    .m_name = "_cimg",
    .m_doc = "CIMG image library",
    .m_size = -1,
    .m_methods = cimg_module_methods
};

PyMODINIT_FUNC PyInit__cimg(void)
{
    cimg_add_ucrt64_dll_directory();

    import_array();

    PyObject *module;

    if (PyType_Ready(&CIMGType) < 0) {
        return NULL;
    }

    if (PyType_Ready(&CIMGBType) < 0) {
        return NULL;
    }

    module =
        PyModule_Create(
            &cimg_module
        );

    if (!module) {
        return NULL;
    }

    Py_INCREF(&CIMGType);

    if (PyModule_AddObject(
            module,
            "cimg",
            (PyObject *)&CIMGType
        ) < 0) {

        Py_DECREF(&CIMGType);
        Py_DECREF(module);

        return NULL;
    }

    Py_INCREF(&CIMGBType);

    if (PyModule_AddObject(
            module,
            "cimgb",
            (PyObject *)&CIMGBType
        ) < 0) {

        Py_DECREF(&CIMGBType);
        Py_DECREF(module);
        return NULL;
    }

    return module;
}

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

    if (!data.data || data.size < 9) {
        free(data.data);
        return NULL;
    }

    uint8_t header[9];

    for (size_t i = 0; i < 9; i++) {
        if (!cimg_decode_character(&data.data[i], &header[i])) {
            free(data.data);
            return NULL;
        }
    }

    uint32_t width =
        ((uint32_t)header[0] << 24) |
        ((uint32_t)header[1] << 16) |
        ((uint32_t)header[2] << 8) |
        (uint32_t)header[3];

    uint32_t height =
        ((uint32_t)header[4] << 24) |
        ((uint32_t)header[5] << 16) |
        ((uint32_t)header[6] << 8) |
        (uint32_t)header[7];

    uint8_t channels = header[8];

    if (width == 0 || height == 0 || (channels != 3 && channels != 4)) {
        free(data.data);
        return NULL;
    }

    cimg_data compressed = {
        .data = data.data + 9,
        .size = data.size - 9
    };

    CIMGImage *image =
        cimg_decompress(
            &compressed,
            width,
            height,
            channels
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
        cimgb_read(filename);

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
        (npy_intp)self->image->channels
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
            (npy_intp)self->image->channels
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

static PyObject *cimg_channels(
    CIMGObject *self,
    void *closure
)
{
    if (!self->image) {
        return PyLong_FromLong(0);
    }

    return PyLong_FromUnsignedLong(
        self->image->channels
    );
}

static PyObject *cimgb_channels(
    CIMGBObject *self,
    void *closure
)
{
    if (!self->image) {
        return PyLong_FromLong(0);
    }

    return PyLong_FromUnsignedLong(
        self->image->channels
    );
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
    {
        "channels",
        (getter)cimg_channels,
        NULL,
        "image channel count (3 = RGB, 4 = RGBA)",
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
    {
        "channels",
        (getter)cimgb_channels,
        NULL,
        "image channel count (3 = RGB, 4 = RGBA)",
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

    PyObject *pixel_arr = PyObject_GetAttrString(image, "pixel_arr");
    if (!pixel_arr) {
        return NULL;
    }

    PyObject *shape = PyObject_GetAttrString(pixel_arr, "shape");
    if (!shape) {
        Py_DECREF(pixel_arr);
        return NULL;
    }

    PyObject *ch_obj = PySequence_GetItem(shape, 2);
    Py_DECREF(shape);
    if (!ch_obj) {
        Py_DECREF(pixel_arr);
        return NULL;
    }

    long channels = PyLong_AsLong(ch_obj);
    Py_DECREF(ch_obj);

    PyObject *pygame = PyImport_ImportModule("pygame.surfarray");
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

    PyObject *transposed = PyObject_CallMethod(pixel_arr, "transpose", "O", axes);
    Py_DECREF(axes);
    Py_DECREF(pixel_arr);
    if (!transposed) {
        Py_DECREF(pygame);
        return NULL;
    }

    /* Fast path: 3-channel RGB */
    if (channels != 4) {
        PyObject *result = PyObject_CallMethod(pygame, "make_surface", "O", transposed);
        Py_DECREF(transposed);
        Py_DECREF(pygame);
        return result;
    }

    /* 4-channel RGBA: slice RGB for make_surface, convert_alpha(), then copy alpha plane */
    PyObject *rgb_slice = PyObject_CallMethod(
        transposed, "__getitem__", "((OOO))",
        Py_None, Py_None, Py_None /* replaced below via PySlice_New */
    );
    Py_XDECREF(rgb_slice);

    PyObject *s_all = PySlice_New(NULL, NULL, NULL);
    PyObject *three = PyLong_FromLong(3);
    PyObject *s_rgb = PySlice_New(NULL, three, NULL);
    Py_DECREF(three);

    PyObject *rgb_idx = PyTuple_Pack(3, s_all, s_all, s_rgb);
    Py_DECREF(s_rgb);

    PyObject *rgb_arr = PyObject_GetItem(transposed, rgb_idx);
    Py_DECREF(rgb_idx);
    if (!rgb_arr) {
        Py_DECREF(s_all);
        Py_DECREF(transposed);
        Py_DECREF(pygame);
        return NULL;
    }

    PyObject *raw_surf = PyObject_CallMethod(pygame, "make_surface", "O", rgb_arr);
    Py_DECREF(rgb_arr);
    if (!raw_surf) {
        Py_DECREF(s_all);
        Py_DECREF(transposed);
        Py_DECREF(pygame);
        return NULL;
    }

    PyObject *alpha_surf = PyObject_CallMethod(raw_surf, "convert_alpha", NULL);
    Py_DECREF(raw_surf);
    if (!alpha_surf) {
        Py_DECREF(s_all);
        Py_DECREF(transposed);
        Py_DECREF(pygame);
        return NULL;
    }

    PyObject *alpha_plane_dst = PyObject_CallMethod(pygame, "pixels_alpha", "O", alpha_surf);
    Py_DECREF(pygame);
    if (!alpha_plane_dst) {
        Py_DECREF(s_all);
        Py_DECREF(transposed);
        Py_DECREF(alpha_surf);
        return NULL;
    }

    PyObject *three_idx = PyLong_FromLong(3);
    PyObject *a_idx = PyTuple_Pack(3, s_all, s_all, three_idx);
    Py_DECREF(s_all);
    Py_DECREF(three_idx);

    PyObject *alpha_plane_src = PyObject_GetItem(transposed, a_idx);
    Py_DECREF(a_idx);
    Py_DECREF(transposed);
    if (!alpha_plane_src) {
        Py_DECREF(alpha_plane_dst);
        Py_DECREF(alpha_surf);
        return NULL;
    }

    PyObject *full_slice = PySlice_New(NULL, NULL, NULL);
    int set_ok = PyObject_SetItem(alpha_plane_dst, full_slice, alpha_plane_src);
    Py_DECREF(full_slice);
    Py_DECREF(alpha_plane_src);
    Py_DECREF(alpha_plane_dst); /* unlocks the surface */

    if (set_ok < 0) {
        Py_DECREF(alpha_surf);
        return NULL;
    }

    return alpha_surf;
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
    cimg_data data = {0};

    if (self->filename) {
        data = cimg_read_data(self->filename);
        if (!data.data) {
            PyErr_SetString(PyExc_OSError, "failed to read CIMG data");
            return NULL;
        }
    } else if (self->image) {
        if (!cimg_compress(self->image, &data)) {
            PyErr_SetString(PyExc_RuntimeError, "failed to compress CIMG image");
            return NULL;
        }
    } else {
        PyErr_SetString(PyExc_ValueError, "cimg object has no image data");
        return NULL;
    }

    PyObject *result = PyUnicode_FromKindAndData(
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

static PyObject *cimg_from_array(PyObject *self, PyObject *args, PyObject *kwargs);
static PyObject *cimg_from_pil(PyObject *self, PyObject *args, PyObject *kwargs);
static PyObject *cimg_from_pyg(PyObject *self, PyObject *args, PyObject *kwargs);
static PyObject *cimg_save(PyObject *self, PyObject *args, PyObject *kwargs);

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

    {
        "save",
        (PyCFunction)(void (*)(void))cimg_save,
        METH_VARARGS | METH_KEYWORDS,
        "save a cimg or cimgb image to disk"
    },

    {
        "from_array",
        (PyCFunction)(void (*)(void))cimg_from_array,
        METH_VARARGS | METH_KEYWORDS,
        "create a cimg or cimgb image from a NumPy array"
    },

    {
        "from_pil",
        (PyCFunction)(void (*)(void))cimg_from_pil,
        METH_VARARGS | METH_KEYWORDS,
        "create a cimg or cimgb image from a Pillow Image"
    },

    {
        "from_pyg",
        (PyCFunction)(void (*)(void))cimg_from_pyg,
        METH_VARARGS | METH_KEYWORDS,
        "create a cimg or cimgb image from a pygame Surface"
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


static CIMGImage *cimg_image_from_ndarray(PyObject *arr_obj)
{
    PyArrayObject *arr = (PyArrayObject *)PyArray_FROM_OTF(
        arr_obj,
        NPY_UINT8,
        NPY_ARRAY_C_CONTIGUOUS | NPY_ARRAY_ALIGNED
    );
    if (!arr) {
        return NULL;
    }

    if (PyArray_NDIM(arr) != 3) {
        Py_DECREF(arr);
        PyErr_SetString(PyExc_ValueError, "expected a 3D array with shape (height, width, channels)");
        return NULL;
    }

    npy_intp *dims = PyArray_DIMS(arr);
    uint32_t height = (uint32_t)dims[0];
    uint32_t width  = (uint32_t)dims[1];
    uint8_t channels = (uint8_t)dims[2];

    if (width == 0 || height == 0 || (channels != 3 && channels != 4)) {
        Py_DECREF(arr);
        PyErr_SetString(PyExc_ValueError, "invalid dimensions or channels (expected 3 or 4)");
        return NULL;
    }

    size_t byte_size = (size_t)width * (size_t)height * (size_t)channels;

    CIMGImage *img = (CIMGImage *)malloc(sizeof(CIMGImage));
    if (!img) {
        Py_DECREF(arr);
        PyErr_NoMemory();
        return NULL;
    }

    img->pixels = (uint8_t *)malloc(byte_size);
    if (!img->pixels) {
        free(img);
        Py_DECREF(arr);
        PyErr_NoMemory();
        return NULL;
    }

    memcpy(img->pixels, PyArray_DATA(arr), byte_size);
    img->width = width;
    img->height = height;
    img->channels = channels;

    Py_DECREF(arr);
    return img;
}

/* Helper: wrap a CIMGImage* into a Python cimg or cimgb object */
static PyObject *cimg_wrap_image(CIMGImage *img, int binary, const char *filename)
{
    if (!img) {
        return NULL;
    }

    const char *default_name = binary ? "created_image.cimgb" : "created_image.cimg";
    char *dup = _strdup(filename ? filename : default_name);
    if (!dup) {
        cimg_free(img);
        return PyErr_NoMemory();
    }

    if (binary) {
        CIMGBObject *obj = (CIMGBObject *)CIMGBType.tp_alloc(&CIMGBType, 0);
        if (!obj) {
            free(dup);
            cimg_free(img);
            return NULL;
        }
        obj->image = img;
        obj->filename = dup;
        return (PyObject *)obj;
    } else {
        CIMGObject *obj = (CIMGObject *)CIMGType.tp_alloc(&CIMGType, 0);
        if (!obj) {
            free(dup);
            cimg_free(img);
            return NULL;
        }
        obj->image = img;
        obj->filename = dup;
        return (PyObject *)obj;
    }
}

/* cimg.from_array(arr, binary=True, filename=None) -> cimg | cimgb */
static PyObject *cimg_from_array(PyObject *self, PyObject *args, PyObject *kwargs)
{
    PyObject *arr_obj;
    int binary = 1;
    const char *filename = NULL;
    static char *kwlist[] = {"arr", "binary", "filename", NULL};

    if (!PyArg_ParseTupleAndKeywords(args, kwargs, "O|pz", kwlist, &arr_obj, &binary, &filename)) {
        return NULL;
    }

    CIMGImage *img = cimg_image_from_ndarray(arr_obj);
    if (!img) {
        return NULL;
    }

    return cimg_wrap_image(img, binary, filename);
}

/* cimg.from_pil(image, binary=True, filename=None) -> cimg | cimgb */
static PyObject *cimg_from_pil(PyObject *self, PyObject *args, PyObject *kwargs)
{
    PyObject *pil_img;
    int binary = 1;
    const char *filename = NULL;
    static char *kwlist[] = {"image", "binary", "filename", NULL};

    if (!PyArg_ParseTupleAndKeywords(args, kwargs, "O|pz", kwlist, &pil_img, &binary, &filename)) {
        return NULL;
    }

    PyObject *mode_obj = PyObject_GetAttrString(pil_img, "mode");
    if (!mode_obj) {
        return NULL;
    }

    const char *mode = PyUnicode_AsUTF8(mode_obj);
    PyObject *converted = NULL;

    if (mode && (strcmp(mode, "RGB") == 0 || strcmp(mode, "RGBA") == 0)) {
        Py_INCREF(pil_img);
        converted = pil_img;
    } else {
        int has_alpha = (mode && (strchr(mode, 'A') != NULL || strcmp(mode, "P") == 0));
        converted = PyObject_CallMethod(pil_img, "convert", "s", has_alpha ? "RGBA" : "RGB");
    }
    Py_DECREF(mode_obj);

    if (!converted) {
        return NULL;
    }

    PyObject *np_mod = PyImport_ImportModule("numpy");
    if (!np_mod) {
        Py_DECREF(converted);
        return NULL;
    }

    PyObject *arr_obj = PyObject_CallMethod(np_mod, "asarray", "O", converted);
    Py_DECREF(np_mod);
    Py_DECREF(converted);
    if (!arr_obj) {
        return NULL;
    }

    CIMGImage *img = cimg_image_from_ndarray(arr_obj);
    Py_DECREF(arr_obj);
    if (!img) {
        return NULL;
    }

    return cimg_wrap_image(img, binary, filename);
}

/* cimg.from_pyg(surface, binary=True, filename=None) -> cimg | cimgb */
static PyObject *cimg_from_pyg(PyObject *self, PyObject *args, PyObject *kwargs)
{
    PyObject *surface;
    int binary = 1;
    const char *filename = NULL;
    static char *kwlist[] = {"surface", "binary", "filename", NULL};

    if (!PyArg_ParseTupleAndKeywords(args, kwargs, "O|pz", kwlist, &surface, &binary, &filename)) {
        return NULL;
    }

    PyObject *pygame_img = PyImport_ImportModule("pygame.image");
    if (!pygame_img) {
        return NULL;
    }

    PyObject *masks = PyObject_CallMethod(surface, "get_masks", NULL);
    if (!masks) {
        Py_DECREF(pygame_img);
        return NULL;
    }
    PyObject *amask_obj = PySequence_GetItem(masks, 3);
    Py_DECREF(masks);
    long amask = amask_obj ? PyLong_AsLong(amask_obj) : 0;
    Py_XDECREF(amask_obj);

    const char *fmt = (amask != 0) ? "RGBA" : "RGB";
    int channels = (amask != 0) ? 4 : 3;

    PyObject *size_tuple = PyObject_CallMethod(surface, "get_size", NULL);
    if (!size_tuple) {
        Py_DECREF(pygame_img);
        return NULL;
    }
    uint32_t width  = (uint32_t)PyLong_AsUnsignedLong(PyTuple_GET_ITEM(size_tuple, 0));
    uint32_t height = (uint32_t)PyLong_AsUnsignedLong(PyTuple_GET_ITEM(size_tuple, 1));
    Py_DECREF(size_tuple);

    PyObject *raw_bytes = PyObject_CallMethod(pygame_img, "tobytes", "Os", surface, fmt);
    Py_DECREF(pygame_img);
    if (!raw_bytes) {
        return NULL;
    }

    char *buf = NULL;
    Py_ssize_t len = 0;
    if (PyBytes_AsStringAndSize(raw_bytes, &buf, &len) < 0) {
        Py_DECREF(raw_bytes);
        return NULL;
    }

    CIMGImage *img = (CIMGImage *)malloc(sizeof(CIMGImage));
    if (!img) {
        Py_DECREF(raw_bytes);
        PyErr_NoMemory();
        return NULL;
    }

    img->pixels = (uint8_t *)malloc((size_t)len);
    if (!img->pixels) {
        free(img);
        Py_DECREF(raw_bytes);
        PyErr_NoMemory();
        return NULL;
    }

    memcpy(img->pixels, buf, (size_t)len);
    img->width = width;
    img->height = height;
    img->channels = (uint8_t)channels;

    Py_DECREF(raw_bytes);
    return cimg_wrap_image(img, binary, filename);
}

/* cimg.save(image, filename=None) -> None */
static PyObject *cimg_save(PyObject *self, PyObject *args, PyObject *kwargs)
{
    PyObject *img_obj;
    const char *filename = NULL;
    static char *kwlist[] = {"image", "filename", NULL};

    if (!PyArg_ParseTupleAndKeywords(args, kwargs, "O|z", kwlist, &img_obj, &filename)) {
        return NULL;
    }

    if (PyObject_TypeCheck(img_obj, &CIMGType)) {
        CIMGObject *cobj = (CIMGObject *)img_obj;
        if (!cobj->image) {
            PyErr_SetString(PyExc_ValueError, "cimg object has no image data");
            return NULL;
        }

        const char *target = filename ? filename : cobj->filename;
        if (!target) {
            PyErr_SetString(PyExc_ValueError, "filename is required for in-memory cimg object");
            return NULL;
        }

        cimg_data out = {0};
        if (!cimg_compress(cobj->image, &out)) {
            PyErr_SetString(PyExc_RuntimeError, "failed to compress CIMG image");
            return NULL;
        }

        int ok = cimg_write_data(target, &out);
        cimg_data_free(&out);

        if (!ok) {
            PyErr_SetString(PyExc_OSError, "failed to write CIMG file");
            return NULL;
        }

        if (filename) {
            char *dup = _strdup(filename);
            if (dup) {
                free(cobj->filename);
                cobj->filename = dup;
            }
        }

        Py_RETURN_NONE;
    }

    if (PyObject_TypeCheck(img_obj, &CIMGBType)) {
        CIMGBObject *bobj = (CIMGBObject *)img_obj;
        if (!bobj->image) {
            PyErr_SetString(PyExc_ValueError, "cimgb object has no image data");
            return NULL;
        }

        const char *target = filename ? filename : bobj->filename;
        if (!target) {
            PyErr_SetString(PyExc_ValueError, "filename is required for in-memory cimgb object");
            return NULL;
        }

        if (!cimgb_write(target, bobj->image)) {
            PyErr_SetString(PyExc_OSError, "failed to write CIMGB file");
            return NULL;
        }

        if (filename) {
            char *dup = _strdup(filename);
            if (dup) {
                free(bobj->filename);
                bobj->filename = dup;
            }
        }

        Py_RETURN_NONE;
    }

    PyErr_SetString(PyExc_TypeError, "expected a cimg or cimgb object");
    return NULL;
}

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

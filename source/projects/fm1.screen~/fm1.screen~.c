/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 R. Luke DuBois */
/* fm1.screen~: an FM-1's screen, from the two audio channels it streams it on (the FM-1's USB audio inputs 3 and 4,
 * docs/FORMAT.md), as a 4-plane char (ARGB) 240 x 240 Jitter matrix.
 *
 *   inlet 1 (signal): the FM-1's channel 3 (the top half)    outlet 1: jit_matrix, a frame as it is decoded
 *   inlet 2 (signal): the FM-1's channel 4 (the bottom half)  outlet 2: frame <n>, blocks <good> <bad>, bits <1|2|4>
 *   bang: the matrix again;  clear: a black matrix, the counts back to 0
 *
 * The samples must arrive untouched: the device's own 44.1 kHz rate (no resampling), no gain. Each is int16 / 32768,
 * so its 16-bit word comes back exactly (fs_word). The audio thread only reads words (fs_chan_push) and, when a block
 * checks out, copies it aside; drawing into the matrix and the output happen on the main thread (a qelem). The
 * channels also work swapped: each block says which half it is. Each block also says its kind (0.2.0): 4-bit, 16
 * colours, 6 frames a second (Solinaesque, Looching 2026, Percolator), or 1-bit, two colours, 24 frames a second
 * (Wavegrains, Blue Vocoder); the matrix is filled either way, the same 240 x 240 ARGB. */
#include "ext.h"
#include "ext_obex.h"
#include "ext_critical.h"
#include "z_dsp.h"
#include "jit.common.h"

#include "fm1screen_decode.h"

typedef struct {
    t_pxobject ob;
    fs_chan_t chan[2];           /* the decoders, one an inlet (audio thread) */
    fs_chan_t ready[2];          /* a half's last block that checked out, by half (copied under the lock) */
    uint8_t pending[2];          /* ready[h] not drawn yet */
    uint32_t frame;              /* the last frame number decoded */
    uint32_t bits;               /* its bits a pixel (1, 2 or 4) */
    t_critical lock;
    void *qelem;                 /* draws and outputs on the main thread */
    void *matrix;                /* 4 char 240 240 */
    t_symbol *mname;
    void *out_matrix, *out_info;
    double sr;
} t_fm1screen;

static t_class *fm1screen_class;
static t_symbol *ps_bits;
static t_symbol *ps_jit_matrix, *ps_char, *ps_lock, *ps_getinfo, *ps_getdata, *ps_clear, *ps_register, *ps_frame,
    *ps_blocks;

/* the matrix, made the first time it is needed. Jitter starts on its own the first time a Jitter object is made;
 * a patch can make this object before any (the help patch does), and then a matrix cannot be made yet: make a
 * jit.matrix box for a moment, which starts Jitter, and try again. */
static void *fm1screen_matrix(t_fm1screen *x)
{
    t_jit_matrix_info info;
    void *m;
    if (x->matrix)
        return x->matrix;
    jit_matrix_info_default(&info);
    info.type = ps_char;
    info.planecount = 4;
    info.dimcount = 2;
    info.dim[0] = FS_W;
    info.dim[1] = FS_H;
    m = jit_object_new(ps_jit_matrix, &info);
    if (!m) {
        t_object *starter = (t_object *)object_new_typed(CLASS_BOX, gensym("jit.matrix"), 0, NULL);
        if (starter)
            object_free(starter);
        m = jit_object_new(ps_jit_matrix, &info);
    }
    if (!m)
        return NULL;
    x->mname = jit_symbol_unique();
    x->matrix = jit_object_method(m, ps_register, x->mname);
    if (x->matrix)
        jit_object_method(x->matrix, ps_clear);
    else
        jit_object_free(m);
    return x->matrix;
}

static void fm1screen_draw_out(t_fm1screen *x)   /* qelem: the halves that came in, into the matrix; then out */
{
    static fs_chan_t half;       /* (main thread only) */
    t_atom_long savelock;        /* (pointer-sized: a long is 32 bits on Windows) */
    long h, drew = 0;
    char *bp = NULL;
    t_jit_matrix_info info;
    t_atom a[2];
    if (!fm1screen_matrix(x)) {                          /* (the halves stay pending; said once, in new) */
        return;
    }
    savelock = (t_atom_long)jit_object_method(x->matrix, ps_lock, 1);
    jit_object_method(x->matrix, ps_getinfo, &info);
    jit_object_method(x->matrix, ps_getdata, &bp);
    for (h = 0; h < 2; h++) {
        int have;
        critical_enter(x->lock);
        have = x->pending[h];
        if (have) {
            memcpy(half.buf, x->ready[h].buf, sizeof half.buf);
            x->pending[h] = 0;
        }
        critical_exit(x->lock);
        if (have && bp) {
            fs_draw(&half, (uint8_t *)bp, info.dimstride[1]);
            x->frame = fs_frame(&half);
            x->bits = fs_bits(&half);
            drew = 1;
        }
    }
    jit_object_method(x->matrix, ps_lock, savelock);
    if (!drew)
        return;
    atom_setlong(a, (t_atom_long)x->chan[0].good + x->chan[1].good);
    atom_setlong(a + 1, (t_atom_long)x->chan[0].bad + x->chan[1].bad);
    outlet_anything(x->out_info, ps_blocks, 2, a);
    atom_setlong(a, (t_atom_long)x->bits);
    outlet_anything(x->out_info, ps_bits, 1, a);
    atom_setlong(a, (t_atom_long)x->frame);
    outlet_anything(x->out_info, ps_frame, 1, a);
    atom_setsym(a, x->mname);
    outlet_anything(x->out_matrix, ps_jit_matrix, 1, a);
}

static void fm1screen_perform64(t_fm1screen *x, t_object *dsp64, double **ins, long numins, double **outs, long numouts,
                                long n, long flags, void *userparam)
{
    long c, i;
    int any = 0;
    for (c = 0; c < 2 && c < numins; c++) {
        const double *in = ins[c];
        fs_chan_t *ch = &x->chan[c];
        for (i = 0; i < n; i++)
            if (fs_chan_push(ch, fs_word(in[i])) == 1) {
                uint32_t h = fs_half(ch);
                critical_enter(x->lock);
                memcpy(x->ready[h].buf, ch->buf, sizeof ch->buf);
                x->pending[h] = 1;
                critical_exit(x->lock);
                any = 1;
            }
    }
    if (any)
        qelem_set(x->qelem);
}

static void fm1screen_dsp64(t_fm1screen *x, t_object *dsp64, short *count, double samplerate, long maxvectorsize,
                            long flags)
{
    x->sr = samplerate;
    if (samplerate != 44100.)
        object_warn((t_object *)x, "the sample rate is %.0f: the FM-1 streams at 44100, and any resampling destroys the "
                                   "data (set Max's audio to 44100, with the FM-1 as the input device)", samplerate);
    object_method(dsp64, gensym("dsp_add64"), x, fm1screen_perform64, 0, NULL);
}

static void fm1screen_bang(t_fm1screen *x)
{
    t_atom a;
    if (!fm1screen_matrix(x)) {
        object_error((t_object *)x, "no matrix: Jitter did not start");
        return;
    }
    atom_setsym(&a, x->mname);
    outlet_anything(x->out_matrix, ps_jit_matrix, 1, &a);
}

static void fm1screen_clear(t_fm1screen *x)
{
    if (fm1screen_matrix(x))
        jit_object_method(x->matrix, ps_clear);
    critical_enter(x->lock);
    fs_chan_init(&x->chan[0]);
    fs_chan_init(&x->chan[1]);
    x->pending[0] = x->pending[1] = 0;
    critical_exit(x->lock);
    x->frame = 0;
}

static void fm1screen_assist(t_fm1screen *x, void *b, long m, long a, char *s)
{
    if (m == ASSIST_INLET)
        snprintf_zero(s, 256, a ? "(signal) the FM-1's channel 4 (screen, bottom half)"
                                : "(signal) the FM-1's channel 3 (screen, top half); bang, clear");
    else
        snprintf_zero(s, 256, a ? "frame <n>, blocks <good> <bad>, bits <1|2|4>" : "jit_matrix: the screen, 4 char 240 240 (ARGB)");
}

static void *fm1screen_new(t_symbol *s, long argc, t_atom *argv)
{
    t_fm1screen *x = (t_fm1screen *)object_alloc(fm1screen_class);
    if (!x)
        return NULL;
    dsp_setup((t_pxobject *)x, 2);
    x->out_info = outlet_new(x, NULL);
    x->out_matrix = outlet_new(x, "jit_matrix");
    fs_chan_init(&x->chan[0]);
    fs_chan_init(&x->chan[1]);
    critical_new(&x->lock);
    x->qelem = qelem_new(x, (method)fm1screen_draw_out);
    if (!fm1screen_matrix(x))
        object_error((t_object *)x, "could not make its matrix (Jitter did not start): will try again when needed");
    return x;
}

static void fm1screen_free(t_fm1screen *x)
{
    dsp_free((t_pxobject *)x);
    if (x->qelem)
        qelem_free(x->qelem);
    if (x->matrix)
        jit_object_free(x->matrix);
    critical_free(x->lock);
}

void ext_main(void *r)
{
    t_class *c = class_new("fm1.screen~", (method)fm1screen_new, (method)fm1screen_free, sizeof(t_fm1screen), NULL,
                           A_GIMME, 0);
    class_addmethod(c, (method)fm1screen_dsp64, "dsp64", A_CANT, 0);
    class_addmethod(c, (method)fm1screen_bang, "bang", 0);
    class_addmethod(c, (method)fm1screen_clear, "clear", 0);
    class_addmethod(c, (method)fm1screen_assist, "assist", A_CANT, 0);
    ps_jit_matrix = gensym("jit_matrix");
    ps_char = gensym("char");
    ps_lock = gensym("lock");
    ps_getinfo = gensym("getinfo");
    ps_getdata = gensym("getdata");
    ps_clear = gensym("clear");
    ps_register = gensym("register");
    ps_frame = gensym("frame");
    ps_bits = gensym("bits");
    ps_blocks = gensym("blocks");
    class_dspinit(c);
    class_register(CLASS_BOX, c);
    fm1screen_class = c;
}

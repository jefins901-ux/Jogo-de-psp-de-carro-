#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspdebug.h>
#include <pspgu.h>
#include <pspgum.h>
#include <math.h>
#include <stdlib.h>

PSP_MODULE_INFO("MiniGTA", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER);

#define RGB(r,g,b) (0xFF000000u|((b)<<16)|((g)<<8)|(r))
#define P 40.0f          /* tamanho do quarteirao */
#define MAP 400.0f
#define NPC 10

typedef struct { unsigned int c; float x, y, z; } V;
typedef struct { float x, z, a, v; } Ent;
static unsigned int __attribute__((aligned(16))) list[262144];

static int exit_cb(int a, int b, void *c) { sceKernelExitGame(); return 0; }
static int cb_thread(SceSize n, void *p) {
    sceKernelRegisterExitCallback(sceKernelCreateCallback("exit", exit_cb, NULL));
    sceKernelSleepThreadCB();
    return 0;
}

static unsigned int shade(unsigned int c, int pct) {
    return RGB((c&255)*pct/100, ((c>>8)&255)*pct/100, ((c>>16)&255)*pct/100);
}

/* caixa: centro x,z; base y; largura, altura, fundo */
static void box(float x, float y, float z, float w, float h, float d, unsigned int c) {
    static const char f[30] = {4,5,6,4,6,7, 1,0,3,1,3,2, 5,1,2,5,2,6, 0,4,7,0,7,3, 3,7,6,3,6,2};
    static const int luz[5] = {100, 85, 65, 70, 55};
    static const int order[5] = {4, 0, 1, 2, 3};
    float X = w/2, Z = d/2;
    float p[8][3] = {{-X,0,-Z},{X,0,-Z},{X,h,-Z},{-X,h,-Z},{-X,0,Z},{X,0,Z},{X,h,Z},{-X,h,Z}};
    V *v = sceGuGetMemory(30 * sizeof(V));
    for (int i = 0; i < 30; i++) {
        int k = (int)f[i];
        v[i].c = shade(c, luz[order[i/6]]);
        v[i].x = x + p[k][0]; v[i].y = y + p[k][1]; v[i].z = z + p[k][2];
    }
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_3D, 30, 0, v);
}

static void quad(float x, float z, float s, unsigned int c) {
    V *v = sceGuGetMemory(6 * sizeof(V));
    float px[6] = {0,s,s,0,s,0}, pz[6] = {0,0,s,0,s,s};
    for (int i = 0; i < 6; i++) { v[i].c = c; v[i].x = x+px[i]; v[i].y = 0; v[i].z = z+pz[i]; }
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_3D, 6, 0, v);
}

static void model(float x, float z, float a) {
    ScePspFVector3 t = {x, 0, z};
    sceGumMatrixMode(GU_MODEL);
    sceGumLoadIdentity();
    sceGumTranslate(&t);
    sceGumRotateY(a);
}

static void car(Ent *e, unsigned int c) {
    model(e->x, e->z, e->a);
    box(0, 0.5f, 0, 2.2f, 0.8f, 4.2f, c);
    box(0, 1.3f, -0.3f, 2.0f, 0.8f, 2.0f, RGB(60,80,110));
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2)
            box(i*1.1f, 0, j*1.4f, 0.4f, 0.9f, 0.9f, RGB(30,30,30));
}

static int solid(float x, float z) {
    if (x < 1 || z < 1 || x > MAP-1 || z > MAP-1) return 1;
    float u = fmodf(x, P), w = fmodf(z, P);
    return u > 16 && u < 38 && w > 16 && w < 38;
}

static void move(Ent *e, float raio) {
    float nx = e->x + sinf(e->a)*e->v, nz = e->z + cosf(e->a)*e->v;
    float s = e->v < 0 ? -raio : raio;
    if (solid(nx + sinf(e->a)*s, nz + cosf(e->a)*s)) e->v = -e->v*0.3f;
    else { e->x = nx; e->z = nz; }
}

int main(void) {
    int th = sceKernelCreateThread("cb", cb_thread, 0x11, 0xFA0, 0, NULL);
    if (th >= 0) sceKernelStartThread(th, 0, NULL);

    pspDebugScreenInitEx(NULL, PSP_DISPLAY_PIXEL_FORMAT_8888, 0);
    sceGuInit();
    sceGuStart(GU_DIRECT, list);
    sceGuDrawBuffer(GU_PSM_8888, (void*)0, 512);
    sceGuDispBuffer(480, 272, (void*)0x88000, 512);
    sceGuDepthBuffer((void*)0x110000, 512);
    sceGuOffset(2048-240, 2048-136);
    sceGuViewport(2048, 2048, 480, 272);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, 480, 272);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_CLIP_PLANES);
    sceGuShadeModel(GU_SMOOTH);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    Ent carro = {7, 20, 0, 0}, pe = {7, 20, 0, 0}, npc[NPC];
    for (int i = 0; i < NPC; i++) {
        float rua = (i % 5)*P*2 + 7;
        if (i & 1) npc[i] = (Ent){rua + 3, 30.0f*i + 20, 0, 0.35f};
        else       npc[i] = (Ent){30.0f*i + 20, rua - 3, GU_PI/2, 0.35f};
    }
    float tx = 87, tz = 127;
    int dentro = 1, grana = 0;
    unsigned int antes = 0;
    void *draw = (void*)0;

    for (;;) {
        SceCtrlData pad;
        sceCtrlReadBufferPositive(&pad, 1);
        unsigned int apertou = pad.Buttons & ~antes;
        antes = pad.Buttons;
        float st = (pad.Lx - 128)/128.0f;
        if (pad.Buttons & PSP_CTRL_LEFT)  st = -1;
        if (pad.Buttons & PSP_CTRL_RIGHT) st = 1;
        if (fabsf(st) < 0.2f) st = 0;

        if (apertou & PSP_CTRL_TRIANGLE) {
            if (dentro) {
                pe = carro; pe.v = 0; dentro = 0; carro.v = 0;
                float lx = pe.x + cosf(carro.a)*2.5f, lz = pe.z - sinf(carro.a)*2.5f;
                if (!solid(lx, lz)) { pe.x = lx; pe.z = lz; }
            } else if (hypotf(pe.x-carro.x, pe.z-carro.z) < 5) dentro = 1;
        }

        Ent *eu = dentro ? &carro : &pe;
        if (dentro) {
            if (pad.Buttons & PSP_CTRL_CROSS)  carro.v += 0.015f;
            if (pad.Buttons & PSP_CTRL_SQUARE) carro.v -= 0.02f;
            carro.v *= 0.985f;
            if (carro.v < -0.3f) carro.v = -0.3f;
            carro.a -= st*carro.v*0.06f;
            move(&carro, 2.2f);
        } else {
            pe.a -= st*0.07f;
            pe.v = (pad.Buttons & (PSP_CTRL_CROSS|PSP_CTRL_UP)) ? 0.2f : 0;
            move(&pe, 0.6f);
        }

        for (int i = 0; i < NPC; i++) {
            npc[i].x += sinf(npc[i].a)*npc[i].v;
            npc[i].z += cosf(npc[i].a)*npc[i].v;
            if (npc[i].x > MAP) npc[i].x = 0;
            if (npc[i].z > MAP) npc[i].z = 0;
            if (hypotf(npc[i].x-carro.x, npc[i].z-carro.z) < 3) carro.v *= 0.5f;
        }
        if (hypotf(eu->x-tx, eu->z-tz) < 5) {
            grana += 100;
            tx = (rand()%10)*P + 7; tz = (rand()%10)*P + 7;
        }

        sceGuStart(GU_DIRECT, list);
        sceGuClearColor(RGB(130,190,240));
        sceGuClearDepth(0);
        sceGuClear(GU_COLOR_BUFFER_BIT|GU_DEPTH_BUFFER_BIT);

        sceGumMatrixMode(GU_PROJECTION);
        sceGumLoadIdentity();
        sceGumPerspective(60, 16.0f/9.0f, 1, 600);
        float dist = dentro ? 13 : 8;
        ScePspFVector3 olho = {eu->x - sinf(eu->a)*dist, dentro ? 7 : 5, eu->z - cosf(eu->a)*dist};
        ScePspFVector3 alvo = {eu->x, 2, eu->z}, cima = {0, 1, 0};
        sceGumMatrixMode(GU_VIEW);
        sceGumLoadIdentity();
        sceGumLookAt(&olho, &alvo, &cima);

        /* chao em pedacos pequenos para o PSP nao cortar */
        model(0, 0, 0);
        int cx = (int)(eu->x/8), cz = (int)(eu->z/8);
        for (int i = cx-12; i <= cx+12; i++)
            for (int j = cz-12; j <= cz+12; j++) {
                if (i < 0 || j < 0 || i >= 50 || j >= 50) continue;
                int rua = (i % 5) < 2 || (j % 5) < 2;
                quad(i*8.0f, j*8.0f, 8, rua ? RGB(70,70,75) : RGB(150,150,140));
            }

        int bx = (int)(eu->x/P), bz = (int)(eu->z/P);
        for (int i = bx-3; i <= bx+3; i++)
            for (int j = bz-3; j <= bz+3; j++) {
                if (i < 0 || j < 0 || i >= 10 || j >= 10) continue;
                int h = (i*37 + j*91) % 7;
                box(i*P+27, 0, j*P+27, 22, 7 + h*3, 22, RGB(120+h*18, 100+(i%3)*40, 90+(j%4)*35));
            }

        box(tx, 0, tz, 2, 8, 2, RGB(255,220,0));
        for (int i = 0; i < NPC; i++) car(&npc[i], RGB(40, 80 + i*15, 200));
        car(&carro, RGB(210,30,30));
        if (!dentro) {
            model(pe.x, pe.z, pe.a);
            box(0, 0, 0, 0.8f, 1.1f, 0.5f, RGB(40,50,120));
            box(0, 1.1f, 0, 1.0f, 1.0f, 0.6f, RGB(240,240,240));
            box(0, 2.1f, 0, 0.6f, 0.6f, 0.6f, RGB(200,150,110));
        }

        sceGuFinish();
        sceGuSync(0, 0);

        pspDebugScreenSetOffset((int)draw);
        pspDebugScreenSetXY(1, 1);
        float dx = tx - eu->x, dz = tz - eu->z;
        pspDebugScreenPrintf("R$ %d   Entrega: %d m", grana, (int)hypotf(dx, dz));

        sceDisplayWaitVblankStart();
        draw = sceGuSwapBuffers();
    }
    return 0;
}

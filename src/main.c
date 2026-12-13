
#include <pspkernel.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include <pspctrl.h>

PSP_MODULE_INFO("Baldis Basics PSP", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);

int main(void)
{
    SceCtrlData pad;
    unsigned int oldButtons = 0;
    int selected = 0;
    int started = 0;

    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    pspDebugScreenInit();

    while (1)
    {
        sceCtrlReadBufferPositive(&pad, 1);

        if (!started)
        {
            if ((pad.Buttons & PSP_CTRL_DOWN) &&
                !(oldButtons & PSP_CTRL_DOWN))
                selected = 1;

            if ((pad.Buttons & PSP_CTRL_UP) &&
                !(oldButtons & PSP_CTRL_UP))
                selected = 0;

            if (pad.Ly > 180)
                selected = 1;

            if (pad.Ly < 70)
                selected = 0;

            if ((pad.Buttons & PSP_CTRL_CROSS) &&
                !(oldButtons & PSP_CTRL_CROSS))
            {
                if (selected == 0)
                    started = 1;
                else
                    break;
            }

            pspDebugScreenClear();
            pspDebugScreenSetXY(8, 3);
            pspDebugScreenPrintf("BALDI'S BASICS PSP");

            pspDebugScreenSetXY(9, 7);
            pspDebugScreenPrintf("MENU PRINCIPAL");

            pspDebugScreenSetXY(10, 11);
            pspDebugScreenPrintf("%s START",
                selected == 0 ? ">" : " ");

            pspDebugScreenSetXY(10, 13);
            pspDebugScreenPrintf("%s EXIT",
                selected == 1 ? ">" : " ");

            pspDebugScreenSetXY(5, 20);
            pspDebugScreenPrintf("CRUCETA / JOYSTICK: MOVER");

            pspDebugScreenSetXY(5, 21);
            pspDebugScreenPrintf("X: SELECCIONAR");

        }
        else
        {
            pspDebugScreenClear();
            pspDebugScreenSetXY(5, 5);
            pspDebugScreenPrintf("BALDI'S BASICS PSP");

            pspDebugScreenSetXY(5, 9);
            pspDebugScreenPrintf("MOTOR DEL JUEGO");

            pspDebugScreenSetXY(5, 12);
            pspDebugScreenPrintf("ETAPA 1: MENU FUNCIONAL");

            pspDebugScreenSetXY(5, 17);
            pspDebugScreenPrintf("PULSA CIRCULO PARA VOLVER");

            if (pad.Buttons & PSP_CTRL_CIRCLE)
                started = 0;
        }

        oldButtons = pad.Buttons;
        sceDisplayWaitVblankStart();
    }

    sceKernelExitGame();
    return 0;
}

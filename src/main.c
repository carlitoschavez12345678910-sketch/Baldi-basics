
#include <pspkernel.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include <pspctrl.h>

PSP_MODULE_INFO("Baldi PSP", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);

int main(void)
{
    pspDebugScreenInit();

    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    pspDebugScreenPrintf("BALDI'S BASICS PSP\n\n");
    pspDebugScreenPrintf("Etapa 1 - Inicio del proyecto\n");
    pspDebugScreenPrintf("PSP-3000\n\n");
    pspDebugScreenPrintf("Proyecto en construccion...");

    sceDisplayWaitVblankStart();
    sceKernelSleepThread();

    return 0;
}

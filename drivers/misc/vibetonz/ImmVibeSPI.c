/*
** =========================================================================
** File:
**     ImmVibeSPI.c
**
** Description: 
**     Device-dependent functions called by Immersion VibeTonz API
**     to control PWM duty cycle, amp enable/disable, save IVT file, etc...
**
** Portions Copyright (c) 2008 Immersion Corporation. All Rights Reserved. 
**
** This file contains Original Code and/or Modifications of Original Code 
** as defined in and that are subject to the GNU Public License v2 - 
** (the 'License'). You may not use this file except in compliance with the 
** License. You should have received a copy of the GNU General Public License 
** along with this program; if not, write to the Free Software Foundation, Inc.,
** 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA or contact 
** VibeTonzSales@immersion.com.
**
** The Original Code and all software distributed under the License are 
** distributed on an 'AS IS' basis, WITHOUT WARRANTY OF ANY KIND, EITHER 
** EXPRESS OR IMPLIED, AND IMMERSION HEREBY DISCLAIMS ALL SUCH WARRANTIES, 
** INCLUDING WITHOUT LIMITATION, ANY WARRANTIES OF MERCHANTABILITY, FITNESS 
** FOR A PARTICULAR PURPOSE, QUIET ENJOYMENT OR NON-INFRINGEMENT. Please see 
** the License for the specific language governing rights and limitations 
** under the License.
** =========================================================================
*/

#include <asm/gpio.h>

#ifdef IMMVIBESPIAPI
#undef IMMVIBESPIAPI
#endif
#define IMMVIBESPIAPI static

#define PWM_DUTY_MAX    579 /* 13MHz / (579 + 1) = 22.4kHz */

#define GP_CLK_M_DEFAULT	21
#define GP_CLK_N_DEFAULT	18000
#define GP_CLK_D_DEFAULT	9000	/* 50% duty cycle */ 
#define IMM_PWM_MULTIPLIER	17778	/* Must be integer */

/*
** Global variables for LRA PWM M,N and D values.
*/
VibeInt32 g_nLRA_GP_CLK_M = GP_CLK_M_DEFAULT;
VibeInt32 g_nLRA_GP_CLK_N = GP_CLK_N_DEFAULT;
VibeInt32 g_nLRA_GP_CLK_D = GP_CLK_D_DEFAULT;
VibeInt32 g_nLRA_GP_CLK_PWM_MUL = IMM_PWM_MULTIPLIER;

static bool g_bAmpEnabled = false;

static struct clk *gp_clk;

/* Variable for setting PWM in Force Out Set */
VibeInt32 g_nForce_32 = 0;

/*
** This function is used to set and re-set the GP_CLK M and N counters
** to output the desired target frequency.
*/
static VibeStatus vibe_set_pwm_freq(void)
{
   /* Put the MND counter in reset mode for programming */
#if 1
   HWIO_OUTM(GP_NS_REG, HWIO_GP_NS_REG_MNCNTR_EN_BMSK, 0);
   HWIO_OUTM(GP_NS_REG, HWIO_GP_NS_REG_PRE_DIV_SEL_BMSK, 0 << HWIO_GP_NS_REG_PRE_DIV_SEL_SHFT);	/* P: 0 => Freq/1, 1 => Freq/2, 4 => Freq/4 */
   HWIO_OUTM(GP_NS_REG, HWIO_GP_NS_REG_SRC_SEL_BMSK, 0 << HWIO_GP_NS_REG_SRC_SEL_SHFT);	/* S : 0 => TXCO(19.2MHz), 1 => Sleep XTAL(32kHz) */
   HWIO_OUTM(GP_NS_REG, HWIO_GP_NS_REG_MNCNTR_MODE_BMSK, 2 << HWIO_GP_NS_REG_MNCNTR_MODE_SHFT);	/* Dual-edge mode */
   HWIO_OUTM(GP_MD_REG, HWIO_GP_MD_REG_M_VAL_BMSK, g_nLRA_GP_CLK_M << HWIO_GP_MD_REG_M_VAL_SHFT);
   HWIO_OUTM(GP_MD_REG, HWIO_GP_MD_REG_D_VAL_BMSK, ( ~((VibeInt16)g_nLRA_GP_CLK_D << 1) ) << HWIO_GP_MD_REG_D_VAL_SHFT);
   HWIO_OUTM(GP_NS_REG, HWIO_GP_NS_REG_GP_N_VAL_BMSK, ~(g_nLRA_GP_CLK_N - g_nLRA_GP_CLK_M) << HWIO_GP_NS_REG_GP_N_VAL_SHFT);
   HWIO_OUTM(GP_NS_REG, HWIO_GP_NS_REG_MNCNTR_EN_BMSK, 1 << HWIO_GP_NS_REG_MNCNTR_EN_SHFT);			           /* Enable M/N counter */
#else
    gp_clk_cfg_enable(~(g_nLRA_GP_CLK_N - g_nLRA_GP_CLK_M),(g_nLRA_GP_CLK_M<<16) 
	                    || ( ~((VibeInt16)(((nForce * g_nLRA_GP_CLK_PWM_MUL) >> 8) + g_nLRA_GP_CLK_D) << 1) ));
#endif
   return VIBE_S_SUCCESS;
}

static VibeStatus vibe_set_pwm_duty(VibeInt8 nForce)
{
   /* Put the MND counter in reset mode for programming */
   g_nForce_32 = ((nForce * g_nLRA_GP_CLK_PWM_MUL) >> 8) + g_nLRA_GP_CLK_D;
   HWIO_OUTM(GP_MD_REG, HWIO_GP_MD_REG_D_VAL_BMSK, ( ~((VibeInt16)g_nForce_32 << 1) ) << HWIO_GP_MD_REG_D_VAL_SHFT);
   return VIBE_S_SUCCESS;
}

static void vtmdrv_gp_clk_mode(int on)
{
    if(on)
	  gpio_tlmm_config(GPIO_CFG(27, 1, GPIO_OUTPUT, GPIO_PULL_DOWN, GPIO_2MA), GPIO_ENABLE);
    else
      gpio_tlmm_config(GPIO_CFG(27, 0, GPIO_OUTPUT, GPIO_NO_PULL, GPIO_2MA), GPIO_ENABLE);
}

static int vibetonze_power(int on)
{
	struct vreg *vreg_vibetoz;

	vreg_vibetoz = vreg_get(0, "gp2");

    if(on)
    {
	  vreg_set_level(vreg_vibetoz, 3000);
	  vreg_enable(vreg_vibetoz);
    }
	else
	{
	  vreg_disable(vreg_vibetoz);
	}
	return 0;
}

/*
** Called to disable amp (disable output force)
*/
IMMVIBESPIAPI VibeStatus ImmVibeSPI_ForceOut_AmpDisable(void)
{
	if (g_bAmpEnabled)
	{
		DbgOut((KERN_DEBUG "ImmVibeSPI_ForceOut_AmpDisable.\n"));

		g_bAmpEnabled = false;
		gpio_direction_output(VIB_ON, 0); // vib_on low		
	}

	return VIBE_S_SUCCESS;
}

/*
** Called to enable amp (enable output force)
*/
IMMVIBESPIAPI VibeStatus ImmVibeSPI_ForceOut_AmpEnable(void)
{
    if (!g_bAmpEnabled)
    {
	    DbgOut((KERN_DEBUG "ImmVibeSPI_ForceOut_AmpEnable.\n"));

	    g_bAmpEnabled = true;
	    gpio_direction_output(VIB_ON, 1); // vib_on High		
    }

    return VIBE_S_SUCCESS;
}

/*
** Called at initialization time to set PWM freq, disable amp, etc...
*/
IMMVIBESPIAPI VibeStatus ImmVibeSPI_ForceOut_Initialize(void)
{
    DbgOut((KERN_DEBUG "ImmVibeSPI_ForceOut_Initialize.\n"));

    /* Disable amp */
  
    vibetonze_power(1);     // power on
    vtmdrv_gp_clk_mode(1);  // gpio_27:gp_clk
  
    gp_clk = clk_get(NULL, "gp_clk");
    if (IS_ERR(gp_clk)) {
	    printk(KERN_ERR "can't find gp_clk\n");
	    return PTR_ERR(gp_clk);
    }
    clk_enable(gp_clk);
    vibe_set_pwm_freq(); // Set GP_CLK frequency to 22.4Khz and Duty Cycle to 50%

    g_bAmpEnabled = true;   /* to force ImmVibeSPI_ForceOut_AmpDisable disabling the amp */
 
    ImmVibeSPI_ForceOut_AmpDisable();

  
    return VIBE_S_SUCCESS;
}

/* Called at suspend function */
IMMVIBESPIAPI VibeStatus IMMVibeSPI_Suspend(void)
{
	clk_disable(gp_clk);
	vibetonze_power(0);
	vtmdrv_gp_clk_mode(0);

	return VIBE_S_SUCCESS;

}

/* Called at resume function */
IMMVIBESPIAPI VibeStatus IMMVibeSPI_Resume(void)
{
	vibetonze_power(1);
	vtmdrv_gp_clk_mode(1);
	clk_enable(gp_clk);
	
	return VIBE_S_SUCCESS;
}



/*
** Called at termination time to set PWM freq, disable amp, etc...
*/
IMMVIBESPIAPI VibeStatus ImmVibeSPI_ForceOut_Terminate(void)
{
    DbgOut((KERN_DEBUG "ImmVibeSPI_ForceOut_Terminate.\n"));

    /* Disable amp */
    ImmVibeSPI_ForceOut_AmpDisable();
    clk_disable(gp_clk);
    vibetonze_power(0);
    vtmdrv_gp_clk_mode(0);

#if 0
    /* Set PWM frequency */
    PWM_CTRL  = 0;                  /* 13Mhz / (0 + 1) = 13MHz */
    PWM_PERIOD = PWM_DUTY_MAX;      /* 13Mhz / (PWM_DUTY_MAX + 1) = 22.4kHz */

    /* Set duty cycle to 50% */
    PWM_DUTY = (PWM_DUTY_MAX+1)>>1; /* Duty cycle range = [0, PWM_DUTY_MAX] */
#endif

    return VIBE_S_SUCCESS;
}

/*
** Called by the real-time loop to set PWM duty cycle, and enable amp if required
*/
IMMVIBESPIAPI VibeStatus ImmVibeSPI_ForceOut_Set(VibeInt8 nForce)
{
	if (nForce == 0)
	{
		ImmVibeSPI_ForceOut_AmpDisable();

	}
	else
	{
		ImmVibeSPI_ForceOut_AmpEnable();
		vibe_set_pwm_duty(nForce);
	}

	return VIBE_S_SUCCESS;
}

/*
** Called to get the device name (device name must be returned as ANSI char)
*/
IMMVIBESPIAPI VibeStatus ImmVibeSPI_Device_GetName(char *szDevName, int nSize)
{
/* The following code is provided as a sample. Please modify as required. */
    if ((!szDevName) || (nSize < 1)) return VIBE_E_FAIL;

    DbgOut((KERN_DEBUG "ImmVibeSPI_Device_GetName.\n"));

    strncpy(szDevName, "Generic Linux Device", nSize-1);
    szDevName[nSize - 1] = '\0';    /* make sure the string is NULL terminated */

    return VIBE_S_SUCCESS;
}


/*
** =========================================================================
** File:
**     VibeOSKernelLinuxTime.c
**
** Description: 
**     Time helper functions for Linux.
**
** Portions Copyright (c) 2008-2009 Immersion Corporation. All Rights Reserved. 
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

#include <linux/mutex.h>

#define TIMER_INCR                      1       /* run timer at 1 jiffie */
#define WATCHDOG_TIMEOUT                10      /* 10 timer cycles = 50ms */

/* Global variables */
static bool g_bTimerStarted = false;
static struct timer_list g_timerList;
static int g_nWatchdogCounter = 0;

DECLARE_MUTEX(g_hMutex);

/* Forward declarations */
static void VibeOSKernelLinuxStartTimer(void);
static void VibeOSKernelLinuxStopTimer(void);

/**
 * sem_is_locked - is the semaphore locked
 * @lock: the semaphore to be queried
 *
 * Returns 1 if the semaphore is locked, 0 if unlocked.
 */
static inline int sem_is_locked(struct semaphore *lock)
{
#if ((LINUX_VERSION_CODE & 0xFFFFFF) < KERNEL_VERSION(2,6,27))
    return atomic_read(&lock->count) != 1;
#else
    return (lock->count) != 1;
#endif
}

static void VibeOSKernelTimerProc(void)
{
    /* Return right away if timer is not supposed to run */
    if (!g_bTimerStarted)
        return;

    if (sem_is_locked(&g_hMutex))
    {
        up(&g_hMutex);
    }
    else
    {
        if ((++g_nWatchdogCounter) > WATCHDOG_TIMEOUT)
        {
            /* Something went wrong. "write" was not called: we need to stop the motor and the timer */
            ImmVibeSPI_ForceOut_Set(0);
            VibeOSKernelLinuxStopTimer();

            /* Reset watchdog counter */
            g_nWatchdogCounter = 0;
        }
    }
}

static void VibeOSKernelLinuxInitTimer(void)
{
    init_timer(&g_timerList);

    /* Initialize a 5ms-timer with VibeOSKernelTimerProc as timer callback */
    g_timerList.function = VibeOSKernelTimerProc;
}

static void VibeOSKernelLinuxStartTimer(void)
{
    /* Reset watchdog counter */
    g_nWatchdogCounter = 0;
    if (!g_bTimerStarted)
    {
        if (!sem_is_locked(&g_hMutex)) down_interruptible(&g_hMutex); /* start locked */

        g_bTimerStarted = true;
    }

    /* start timer */
    g_timerList.expires = jiffies + TIMER_INCR;
    add_timer(&g_timerList);

    /* 
    ** Use interruptible version of down to be safe 
    ** (try to not being stuck here if the mutex is not freed for any reason)
    */
    down_interruptible(&g_hMutex);  /* wait for the mutex to be freed by the timer */
}

static void VibeOSKernelLinuxStopTimer(void)
{
    del_timer_sync(&g_timerList);

    if (g_bTimerStarted)
    {
        g_bTimerStarted = false;
    }
} 

static void VibeOSKernelLinuxTerminateTimer(void)
{
    VibeOSKernelLinuxStopTimer();
    if (sem_is_locked(&g_hMutex)) up(&g_hMutex);

    /* The 5ms-timer termination code should go here */
}

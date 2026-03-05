
#include <linux/kernel.h>
#include <linux/i2c.h>

#include <linux/slab.h>
#include <mach/gpio.h>
#include <linux/miscdevice.h>
#include <linux/delay.h>
#include <linux/input.h>
#include <mach/vreg.h>
#include <asm/io.h>

#include <linux/uaccess.h>


#define REG_VCELL	0x2
#define REG_SOC     0x4
#define REG_MODE	0x6
#define REG_VERSION 0x8
#define REG_RCOMP	0xC
#define REG_COMMAND	0xFE

#define CMD_QUICK_START 0x40
#define CMD_POR 0x54
#define CMD_RCOMP 0xA5

#define DEVICE_NAME	"max17040_driver"

static DECLARE_WAIT_QUEUE_HEAD(g_data_ready_wait_queue);

/*static functions*/
static int max17040_probe (struct i2c_client *);
static int max17040_remove(struct i2c_client *);
static int max17040_suspend(struct i2c_client *, pm_message_t mesg);
static int max17040_resume(struct i2c_client *);
int check_max17040_version(void);
int max17040_read(u8 reg);
int max17040_write(u8 reg, u8 command);
int get_max17040_RCOMP(void);
int cmd_max17040_quick_start(void);
int cmd_max17040_set_RCOMP(void);

extern int max17040_probe_flag;

struct max17040_data {
	struct work_struct work;
};

static const struct i2c_device_id max17040_id[] = {
	{ "max17040_driver", 0 },
	{ }
};

MODULE_DEVICE_TABLE(i2c, max17040_id);

static struct i2c_driver max17040_i2c_driver =
{
	.id_table	= max17040_id,	
    .probe = max17040_probe,
    .remove = max17040_remove,
    .suspend = max17040_suspend,
    .resume = max17040_resume,
    .driver = {
        .name = "max17040_driver",
    },
};


static struct i2c_client *max17040_client;


static int max17040_open(struct inode *ip, struct file *fp)
{
	return 0;
}

static int max17040_release(struct inode *ip, struct file *fp)
{
	return 0;
}

static long max17040_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
	return 0;
}

static int max17040_init_client(struct i2c_client *client)
{
	/* Initialize the fsa9480 Chip */
	init_waitqueue_head(&g_data_ready_wait_queue);
	return 0;
}

static struct file_operations max17040_fops = {
        .owner 	= THIS_MODULE,
        .open 	= max17040_open,
        .release = max17040_release,
        .unlocked_ioctl = max17040_ioctl,
};

static struct miscdevice max17040_device = {
        .minor 	= MISC_DYNAMIC_MINOR,
        .name 	= "max17040_driver",
        .fops 	= &max17040_fops,
};


static int max17040_probe (struct i2c_client *client)
{
    int ret = 0;

    if( strcmp(client->name, DEVICE_NAME) != 0 )
    {
        ret = -1;
        printk(KERN_ERR"max17040 : device not supported\n");
    }

	max17040_client=client;

	misc_register(&max17040_device);

	max17040_probe_flag = 1;

	printk(KERN_INFO "max17040_probe RCOMP : 0x%x, max17040_probe_flag = %d \n", get_max17040_RCOMP(), max17040_probe_flag);

    return ret;
}

static int max17040_remove(struct i2c_client *client)
{
    int ret = 0;
    return ret;
}

static int max17040_suspend(struct i2c_client *client, pm_message_t mesg)
{
    return 0;
}

static int max17040_resume(struct i2c_client *client)
{
    return 0;
}

int max17040_i2c_drv_init(void)
{	
    int ret = 0;
    if ( (ret = i2c_add_driver(&max17040_i2c_driver) < 0) ) 
    {
        ret=-1;
    }
    return ret;
}

void max17040_i2c_drv_exit(void)
{
    i2c_del_driver(&max17040_i2c_driver);
	return;
}

int check_max17040_version(void)
{
	int version = max17040_read(REG_VERSION);
	return version;
}

int get_max17040_battery_adc(void)
{
	int vol;
	
	vol = max17040_read(REG_VCELL);

	if(vol < 0)
	{
        return vol;
	}
	
	return (vol>>4)*125/100;
}

int get_max17040_battery_soc(void)
{
    int soc = max17040_read(REG_SOC); 
    if(soc < 0)
    {
        return soc;
    }

    return soc>>8; 
}
int get_max17040_battery_precision_soc(void)
{
    int soc = max17040_read(REG_SOC); 
    return ((soc>>8) *100) + (soc & 0xff)*4/10 ; 
}

int get_max17040_RCOMP(void)
{
    int rcomp = max17040_read(REG_RCOMP); 
    return rcomp; 
}

int cmd_max17040_quick_start(void)
{
    int ret = max17040_write(REG_MODE, CMD_QUICK_START); 
    return ret ; 
}

int cmd_max17040_set_RCOMP(void)
{
	int ret = max17040_write(REG_RCOMP, CMD_RCOMP); 
      return ret ; 
}


EXPORT_SYMBOL(get_max17040_battery_adc); 
EXPORT_SYMBOL(get_max17040_battery_soc); 

int max17040_read(u8 reg)
{
	int ret = 0;
    struct i2c_msg msg[2];
    u8 buf[2];	
	
    msg[0].addr	= max17040_client->addr;
    msg[0].flags = 0;//I2C_M_WR;
    msg[0].len = 1;
    msg[0].buf = &reg;

    msg[1].addr	= max17040_client->addr;
    msg[1].flags = I2C_M_RD;
    msg[1].len = 2;
    msg[1].buf = buf;
	
    ret = i2c_transfer(max17040_client->adapter, msg, 2);
	
	if(ret < 0)
	{
		return -1;
	}
	ret = buf[0] << 8 | buf[1];

	return ret;
}

int max17040_write(u8 reg, u8 command)
{
    int ret = 0;
    u8 buf[3];
    
    buf[0] = reg;
    buf[1] = command;    
    buf[2] = 0x0; 
	
    struct i2c_msg msg[] = {
		{
			.addr = max17040_client->addr,
			.flags = 0,
			.len = 3,
			.buf = buf,		
		},
	};    
	
    ret = i2c_transfer(max17040_client->adapter, msg, 1);
	
	if(ret < 0)
	{
		return ret;
	}
	return ret;
}

	
module_init(max17040_i2c_drv_init);
module_exit(max17040_i2c_drv_exit);



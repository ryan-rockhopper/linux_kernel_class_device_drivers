#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/slab.h>
#include <linux/kobject.h>
#include <linux/sysfs.h>
#include <linux/device.h>

#define DEVICE_NAME "caesar_cipher"
#define CLASS_NAME  "caesar"
#define BUFFER_SIZE 4096

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Gemini AI");
MODULE_DESCRIPTION("A Caesar Cipher Kernel Character Driver");

static int major_number;
static char *kernel_buffer;
static int shift_key = 3;
static struct class* caesar_class  = NULL;
static struct device* caesar_device = NULL;
static struct kobject *caesar_kobj;

// Caesar Cipher Logic: E(x) = (x + n) mod 26
static void caesar_encrypt(char *data, int len, int shift) {
    int i;
    for (i = 0; i < len; i++) {
        if (data[i] >= 'A' && data[i] <= 'Z') {
            data[i] = ((data[i] - 'A' + shift) % 26 + 26) % 26 + 'A';
        } else if (data[i] >= 'a' && data[i] <= 'z') {
            data[i] = ((data[i] - 'a' + shift) % 26 + 26) % 26 + 'a';
        }
    }
}

// --- File Operations ---

static ssize_t dev_read(struct file *filep, char *buffer, size_t len, loff_t *offset) {
    int error_count = 0;
    size_t datalen = strlen(kernel_buffer);

    if (*offset >= datalen) return 0;
    if (len > datalen - *offset) len = datalen - *offset;

    error_count = copy_to_user(buffer, kernel_buffer + *offset, len);

    if (error_count == 0) {
        *offset += len;
        return len;
    } else {
        return -EFAULT;
    }
}

static ssize_t dev_write(struct file *filep, const char *buffer, size_t len, loff_t *offset) {
    size_t copy_size = (len < BUFFER_SIZE - 1) ? len : BUFFER_SIZE - 1;
    
    memset(kernel_buffer, 0, BUFFER_SIZE);
    if (copy_from_user(kernel_buffer, buffer, copy_size)) {
        return -EFAULT;
    }

    caesar_encrypt(kernel_buffer, copy_size, shift_key);
    return len;
}

static struct file_operations fops = {
    .read = dev_read,
    .write = dev_write,
};

// --- Sysfs Attributes ---

static ssize_t shift_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf) {
    return sprintf(buf, "%d\n", shift_key);
}

static ssize_t shift_store(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count) {
    sscanf(buf, "%d", &shift_key);
    return count;
}

static struct kobj_attribute shift_attribute = __ATTR(shift, 0664, shift_show, shift_store);

// --- Init & Exit ---

static int __init caesar_init(void) {
    major_number = register_chrdev(0, DEVICE_NAME, &fops);
    if (major_number < 0) return major_number;

    caesar_class = class_create(CLASS_NAME);
    caesar_device = device_create(caesar_class, NULL, MKDEV(major_number, 0), NULL, DEVICE_NAME);
    
    kernel_buffer = kmalloc(BUFFER_SIZE, GFP_KERNEL);
    
    // Create /sys/kernel/caesar_config/shift
    caesar_kobj = kobject_create_and_add("caesar_config", kernel_kobj);
    sysfs_create_file(caesar_kobj, &shift_attribute.attr);

    return 0;
}

static void __exit caesar_exit(void) {
    kobject_put(caesar_kobj);
    kfree(kernel_buffer);
    device_destroy(caesar_class, MKDEV(major_number, 0));
    class_unregister(caesar_class);
    class_destroy(caesar_class);
    unregister_chrdev(major_number, DEVICE_NAME);
}

module_init(caesar_init);
module_exit(caesar_exit);
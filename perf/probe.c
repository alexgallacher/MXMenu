// Temporary probe: which HID reception strategies avoid movement wakeups?
#include <IOKit/hid/IOHIDLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <unistd.h>
#include <mach/mach_time.h>
typedef struct __IOHIDUserDevice *UD;
extern UD IOHIDUserDeviceCreateWithProperties(CFAllocatorRef, CFDictionaryRef, IOOptionBits);
extern IOReturn IOHIDUserDeviceHandleReportWithTimeStamp(UD, uint64_t, const uint8_t*, CFIndex);
static const uint8_t desc[]={0x05,1,9,2,0xA1,1,0x85,2,9,1,0xA1,0,0x95,0x10,0x75,1,0x15,0,0x25,1,5,9,0x19,1,0x29,0x10,0x81,2,5,1,0x16,1,0xF8,0x26,0xFF,7,0x75,0x0C,0x95,2,9,0x30,9,0x31,0x81,6,0x15,0x81,0x25,0x7F,0x75,8,0x95,1,9,0x38,0x81,6,0xC0,0xC0,
 6,0x43,0xFF,0x0A,2,2,0xA1,1,0x85,0x11,0x75,8,0x95,0x13,0x15,0,0x26,0xFF,0,9,2,0x81,0,9,2,0x91,0,0xC0};
static int raw,val;
static void onraw(void*c,IOReturn r,void*s,IOHIDReportType t,uint32_t id,uint8_t*b,CFIndex n){raw++;}
static void onq(void*c,IOReturn r,void*s){IOHIDValueRef v;while((v=IOHIDQueueCopyNextValueWithTimeout((IOHIDQueueRef)c,0))){if(val<8){long n=IOHIDValueGetLength(v);const uint8_t*p=IOHIDValueGetBytePtr(v);printf("  value cookie %u len %ld:",IOHIDElementGetCookie(IOHIDValueGetElement(v)),n);for(long i=0;i<n&&i<24;i++)printf(" %02x",p[i]);puts("");}val++;CFRelease(v);}}
static void cb(void*c,IOReturn r,void*s,IOHIDDeviceRef d){puts("matched without manager open");*(IOHIDDeviceRef*)c=(IOHIDDeviceRef)CFRetain(d);}
static void setn(CFMutableDictionaryRef d,CFStringRef k,int v){CFNumberRef n=CFNumberCreate(0,kCFNumberIntType,&v);CFDictionarySetValue(d,k,n);CFRelease(n);}
static UD ud;
static void pump(int n){for(int i=0;i<n;i++){uint8_t m[7]={2,0,0,i&15,0,0,0};IOHIDUserDeviceHandleReportWithTimeStamp(ud,mach_absolute_time(),m,7);if(i%50==0){uint8_t l[20]={0x11,0xff,1,0x0a,82};IOHIDUserDeviceHandleReportWithTimeStamp(ud,mach_absolute_time(),l,20);}CFRunLoopRunInMode(kCFRunLoopDefaultMode,0.004,false);}}
int main(void){setvbuf(stdout,0,_IONBF,0);
 CFMutableDictionaryRef p=CFDictionaryCreateMutable(0,0,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
 CFDataRef dd=CFDataCreate(0,desc,sizeof desc);CFDictionarySetValue(p,CFSTR("ReportDescriptor"),dd);
 setn(p,CFSTR("VendorID"),0x46d);setn(p,CFSTR("ProductID"),0xb042);CFDictionarySetValue(p,CFSTR("Product"),CFSTR("MX Master 4"));CFDictionarySetValue(p,CFSTR("Transport"),CFSTR("Bluetooth Low Energy"));
 ud=IOHIDUserDeviceCreateWithProperties(0,p,0);printf("userdevice %p\n",(void*)ud);if(!ud)return 2;
 IOHIDManagerRef m=IOHIDManagerCreate(0,0);CFMutableDictionaryRef q=CFDictionaryCreateMutable(0,0,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
 setn(q,CFSTR("VendorID"),0x46d);setn(q,CFSTR("DeviceUsagePage"),0xff43);IOHIDManagerSetDeviceMatching(m,q);
 IOHIDDeviceRef d=0;IOHIDManagerRegisterDeviceMatchingCallback(m,cb,&d);IOHIDManagerScheduleWithRunLoop(m,CFRunLoopGetMain(),kCFRunLoopDefaultMode);
 CFRunLoopRunInMode(kCFRunLoopDefaultMode,2,false);
 if(!d){printf("no match; manager open %x\n",IOHIDManagerOpen(m,0));CFRunLoopRunInMode(kCFRunLoopDefaultMode,2,false);} if(!d)return 3;
 CFTypeRef ire=IOHIDDeviceGetProperty(d,CFSTR("InputReportElements"));printf("InputReportElements:\n");if(ire)CFShow(ire);
 printf("open %x\n",IOHIDDeviceOpen(d,0));
 static uint8_t buf[64];
 CFMutableDictionaryRef em=CFDictionaryCreateMutable(0,0,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);setn(em,CFSTR("ReportID"),0x11);
 CFArrayRef els=IOHIDDeviceCopyMatchingElements(d,em,0);
 for(int mode=0;mode<2;mode++){ // 0 published elements, 1 report-handler element
  IOHIDQueueRef hq=IOHIDQueueCreate(0,d,1000,1);
  if(mode==0){for(CFIndex i=0;els&&i<CFArrayGetCount(els);i++){IOHIDElementRef e=(void*)CFArrayGetValueAtIndex(els,i);int t=IOHIDElementGetType(e);if(i<30)printf(" el cookie %u type %d usage %x:%x size %u count %u\n",IOHIDElementGetCookie(e),t,IOHIDElementGetUsagePage(e),IOHIDElementGetUsage(e),IOHIDElementGetReportSize(e),IOHIDElementGetReportCount(e));if(t<=5)IOHIDQueueAddElement(hq,e);}}
  else if(ire){for(CFIndex i=0;i<CFArrayGetCount(ire);i++){CFDictionaryRef ed=CFArrayGetValueAtIndex(ire,i);int id=0;CFNumberRef n=CFDictionaryGetValue(ed,CFSTR("ReportID"));if(n)CFNumberGetValue(n,kCFNumberIntType,&id);if(id==0x11){IOHIDElementRef e=IOHIDElementCreateWithDictionary(0,ed);printf(" made %p\n",(void*)e);if(e)IOHIDQueueAddElement(hq,e);}}}
  IOHIDQueueRegisterValueAvailableCallback(hq,onq,hq);IOHIDQueueScheduleWithRunLoop(hq,CFRunLoopGetMain(),kCFRunLoopDefaultMode);IOHIDQueueStart(hq);
  val=0;pump(500);printf("mode %d: 500 moves + 10 hidpp -> %d values\n",mode,val);IOHIDQueueStop(hq);IOHIDQueueUnscheduleFromRunLoop(hq,CFRunLoopGetMain(),kCFRunLoopDefaultMode);
 }
 IOHIDDeviceRegisterInputReportCallback(d,buf,64,onraw,0);IOHIDDeviceScheduleWithRunLoop(d,CFRunLoopGetMain(),kCFRunLoopDefaultMode);
 pump(500);printf("raw: 510 reports -> %d callbacks\n",raw);
 IOHIDDeviceUnscheduleFromRunLoop(d,CFRunLoopGetMain(),kCFRunLoopDefaultMode);raw=0;pump(500);printf("unscheduled: %d callbacks\n",raw);
 IOHIDDeviceScheduleWithRunLoop(d,CFRunLoopGetMain(),kCFRunLoopDefaultMode);raw=0;pump(500);printf("rescheduled: %d callbacks\n",raw);
 return 0;}

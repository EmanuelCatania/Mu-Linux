#import "platform/SDL3/MacPerf.h"
#import <Foundation/Foundation.h>
#import <pthread.h>

namespace Platform {

void TuneMacProcess()
{
    static dispatch_once_t once;
    static id activity;
    dispatch_once(&once, ^{
        @autoreleasepool {
            activity = [[NSProcessInfo processInfo]
                beginActivityWithOptions:(NSActivityUserInitiated | NSActivityLatencyCritical)
                                  reason:@"MU 97k"];
        }
        pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
        pthread_setname_np("mu97k-main");
    });
}

}

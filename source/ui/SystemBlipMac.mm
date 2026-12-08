#import <AppKit/AppKit.h>
#include <cstddef>

namespace illukey
{
    void playMacWavData (const void* data, size_t size);

    void playMacWavData (const void* data, size_t size)
    {
        @autoreleasepool
        {
            NSData* nsData = [NSData dataWithBytes:data length:size];
            NSSound* sound = [[NSSound alloc] initWithData:nsData];
            if (sound != nil)
            {
                [sound setVolume:0.35f];
                [sound play];
            }
        }
    }
}

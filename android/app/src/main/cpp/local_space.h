#pragma once
#include <openxr/openxr.h>
#include <algorithm>
#include <vector>

// LOCAL poses on opposite sides of a changeTime cannot be differenced.
// Keep future changes until we actually sample, not just until xrWaitFrame.
class LocalSpaceChanges {
    XrTime lastSample=0;
    std::vector<XrTime> pending;
public:
    void observe(XrSession session,const XrEventDataReferenceSpaceChangePending& change) {
        if(change.session==session && change.referenceSpaceType==XR_REFERENCE_SPACE_TYPE_LOCAL
           && change.changeTime>lastSample)
            pending.push_back(change.changeTime);
    }

    bool advance(XrTime time) {
        lastSample=time;
        if(pending.empty()) return false;
        const auto first=std::remove_if(pending.begin(),pending.end(),
                                        [time](XrTime t){return t<=time;});
        if(first==pending.end()) return false;
        pending.erase(first,pending.end());
        return true;
    }
};

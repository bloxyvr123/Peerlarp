#pragma once
// Pure timing policy: no networking, threads, sleeping or platform calls.
struct PeerSlopStartupUpdateDelay {
    unsigned started,title,address;
    bool tracking;
    PeerSlopStartupUpdateDelay():started(0),title(0),address(0),tracking(false){}
    bool Ready(unsigned now,bool connected,unsigned currentTitle,unsigned currentAddress) {
        if(!connected){tracking=false;return false;}
        if(!tracking||title!=currentTitle||address!=currentAddress){
            tracking=true;started=now;title=currentTitle;address=currentAddress;
            return false;
        }
        return (unsigned)(now-started)>=15000;
    }
};

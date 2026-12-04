#include "playlist.inl"
#include "automation.inl"

struct RollCursor { int base, pitch, step, width; int grid=1; };
static constexpr int rollLabel = 36;
static LRESULT CALLBACK rollGrid(HWND grid, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data) {
    auto& cur = *reinterpret_cast<RollCursor*>(data);
    RECT rect;
    GetClientRect(grid, &rect);
    if (msg == WM_GETDLGCODE) return DLGC_WANTARROWS | DLGC_WANTCHARS;
    bool toggle = false;
    if (msg == WM_LBUTTONDOWN && GET_X_LPARAM(lp) >= rollLabel) {
        SetFocus(grid);
        cur.step = std::clamp((GET_X_LPARAM(lp)-rollLabel)*cur.width / (int)(rect.right-rollLabel), 0, cur.width-1);
        cur.pitch = 11 - std::clamp(GET_Y_LPARAM(lp)*12 / (int)rect.bottom, 0, 11);
        toggle = true;
    } else if (msg == WM_KEYDOWN) {
        switch (wp) {
        case VK_LEFT: cur.step = std::max(0,cur.step-1); break;
        case VK_RIGHT: cur.step = std::min(cur.width-1,cur.step+1); break;
        case VK_UP: cur.pitch = std::min(11,cur.pitch+1); break;
        case VK_DOWN: cur.pitch = std::max(0,cur.pitch-1); break;
        case VK_SPACE: toggle = true; break;
        default: return DefSubclassProc(grid,msg,wp,lp);
        }
    } else return DefSubclassProc(grid,msg,wp,lp);
    if (toggle) {
        cur.step=beat::snap(cur.step,cur.grid,cur.width);
        int vel=std::clamp((int)GetDlgItemInt(GetParent(grid),609,nullptr,FALSE),1,127);
        int gate=std::clamp((int)GetDlgItemInt(GetParent(grid),610,nullptr,FALSE),1,32);
        pushUndo();
        EnterCriticalSection(&g_cs);
        auto& row = g_proj.pat[g_proj.curPat].tr[g_sel];
        unsigned bit = 1u << cur.step;
        int offset = cur.base + cur.pitch;
        auto& d=row.detail[cur.step];
        bool active=(row.steps&bit)!=0;
        bool add=false;
        if(active && row.off[cur.step]==offset){
            auto* replacement=std::find_if(std::begin(d.harmony),std::end(d.harmony),[](auto n){return n.velocity!=0;});
            if(replacement!=std::end(d.harmony)){
                row.off[cur.step]=replacement->pitch;d.velocity=replacement->velocity;d.gate=replacement->gate;*replacement={};
            }else{row.steps&=~bit;row.accents&=~bit;d={};}
        }else if(!active){
            row.steps|=bit;row.off[cur.step]=(signed char)offset;d={};
            d.velocity=(unsigned char)vel;d.gate=(unsigned char)gate;add=true;
        }else{
            auto* existing=std::find_if(std::begin(d.harmony),std::end(d.harmony),[&](auto n){return n.velocity&&n.pitch==offset;});
            if(existing!=std::end(d.harmony))*existing={};
            else {
                auto* slot=std::find_if(std::begin(d.harmony),std::end(d.harmony),[](auto n){return !n.velocity;});
                if(slot!=std::end(d.harmony)){*slot={(signed char)offset,(unsigned char)vel,(unsigned char)gate};add=true;}
                else MessageBeep(MB_ICONINFORMATION);
            }
        }
        if(add)g_liveEngine.playNote(g_proj,g_sel,channelRootMidi(g_sel)+offset,vel,false,gate*beat::frames(g_proj.tempo,g_proj.swing,cur.step));
        LeaveCriticalSection(&g_cs);
    }
    InvalidateRect(grid,nullptr,FALSE);
    return 0;
}

static INT_PTR CALLBACK pianoEditor(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    auto* cur = reinterpret_cast<RollCursor*>(GetWindowLongPtrW(dlg,DWLP_USER));
    if (msg == WM_INITDIALOG) {
        cur = reinterpret_cast<RollCursor*>(lp);
        SetWindowLongPtrW(dlg,DWLP_USER,lp);
        SetWindowTextW(dlg,(std::wstring(L"Piano roll - ") + kKindName[g_sel]).c_str());
        HWND grid = GetDlgItem(dlg,605);
        SetWindowSubclass(grid,rollGrid,1,(DWORD_PTR)cur);
        SetDlgItemInt(dlg,609,100,FALSE);SetDlgItemInt(dlg,610,1,FALSE);
        const wchar_t* grids[]={L"1/16",L"1/8",L"1/4"};populateCombo(dlg,611,grids,3,0);
        SetFocus(grid);
        return FALSE;
    }
    if (!cur) return FALSE;
    if (msg == WM_DRAWITEM && wp == 605) {
        auto item = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        RECT rc=item->rcItem;
        HDC dc=item->hDC;
        fill(dc,rc,C_PANEL);
        const auto& row=g_proj.pat[g_proj.curPat].tr[g_sel];
        for (int p=0;p<12;++p) {
            int top=(11-p)*rc.bottom/12, bottom=(12-p)*rc.bottom/12;
            wchar_t name[16];
            midiNoteName(channelRootMidi(g_sel)+cur->base+p,name,16);
            drawText(dc,{3,top,rollLabel,bottom},name,C_CREAM,g_fontTiny);
            int heldUntil=0;
            for (int s=0;s<cur->width;++s) {
                int left=rollLabel+s*(rc.right-rollLabel)/cur->width;
                int right=rollLabel+(s+1)*(rc.right-rollLabel)/cur->width;
                RECT cell={left,top,right-1,bottom-1};
                int pitch=cur->base+p;
                auto& d=row.detail[s];
                bool harmony=std::any_of(std::begin(d.harmony),std::end(d.harmony),[&](auto n){return n.velocity&&n.pitch==pitch;});
                bool active=(row.steps & (1u<<s)) && (row.off[s]==pitch||harmony);
                fill(dc,cell,active?kKindColor[g_sel]:(s%4==0?C_BEAT:C_CELL));
                if(active){
                    int gate=row.off[s]==pitch?d.gate:0;
                    for(auto n:d.harmony)if(n.velocity&&n.pitch==pitch)gate=std::max(gate,(int)n.gate);
                    heldUntil=std::max(heldUntil,s+gate);
                }else if(s<heldUntil){
                    RECT sustain={left,top+(bottom-top)/3,right,top+2*(bottom-top)/3};
                    fill(dc,sustain,kKindColor[g_sel]);
                }
                if (s==cur->step && p==cur->pitch) FrameRect(dc,&cell,(HBRUSH)GetStockObject(WHITE_BRUSH));
            }
        }
        wchar_t name[16], status[64];
        midiNoteName(channelRootMidi(g_sel)+cur->base+cur->pitch,name,16);
        swprintf(status,64,L"Step %d of %d    %ls",cur->step+1,cur->width,name);
        SetDlgItemTextW(dlg,608,status);
        return TRUE;
    }
    if (msg==WM_COMMAND && (LOWORD(wp)==606 || LOWORD(wp)==607)) {
        cur->base=std::clamp(cur->base+(LOWORD(wp)==606?-12:12),MIN_OFF,MAX_OFF-11);
        HWND grid=GetDlgItem(dlg,605);
        SetFocus(grid);
        InvalidateRect(grid,nullptr,FALSE);
        return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(wp)==611 && HIWORD(wp)==CBN_SELCHANGE){
        cur->grid=1<<SendDlgItemMessageW(dlg,611,CB_GETCURSEL,0,0);return TRUE;
    }
    if(msg==WM_COMMAND && (LOWORD(wp)==612||LOWORD(wp)==613)){
        auto& row=g_proj.pat[g_proj.curPat].tr[g_sel];
        int vel=std::clamp((int)GetDlgItemInt(dlg,609,nullptr,FALSE),1,127);
        int gate=std::clamp((int)GetDlgItemInt(dlg,610,nullptr,FALSE),1,32);
        if(LOWORD(wp)==612){
            int offset=cur->base+cur->pitch;
            if(!(row.steps&(1u<<cur->step)))return TRUE;
            auto& d=row.detail[cur->step];
            pushUndo();EnterCriticalSection(&g_cs);
            if(row.off[cur->step]==offset){d.velocity=(unsigned char)vel;d.gate=(unsigned char)gate;}
            else for(auto& n:d.harmony)if(n.velocity&&n.pitch==offset){n.velocity=(unsigned char)vel;n.gate=(unsigned char)gate;}
            LeaveCriticalSection(&g_cs);
        }else{
            // Preserve every chord. If two onsets collide, keep the later
            // source at its original location instead of dropping notes.
            PatternTrack next=row;
            unsigned occupied=row.steps;
            for(int s=0;s<cur->width;++s){
                if(!(row.steps&(1u<<s)))continue;
                int dst=beat::snap(s,cur->grid,cur->width);
                if(dst==s || (occupied&(1u<<dst)))continue;
                unsigned from=1u<<s,to=1u<<dst;
                occupied=(occupied&~from)|to;
                next.steps=(next.steps&~from)|to;
                next.accents&=~(from|to);
                if(row.accents&from)next.accents|=to;
                next.off[dst]=row.off[s];next.detail[dst]=row.detail[s];next.detail[s]={};
            }
            pushUndo();EnterCriticalSection(&g_cs);row=next;LeaveCriticalSection(&g_cs);
        }
        InvalidateRect(GetDlgItem(dlg,605),nullptr,FALSE);return TRUE;
    }
    if (msg==WM_CLOSE || (msg==WM_COMMAND && (LOWORD(wp)==IDOK || LOWORD(wp)==IDCANCEL))) {
        EndDialog(dlg,IDOK); return TRUE;
    }
    return FALSE;
}

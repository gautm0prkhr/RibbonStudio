struct GainLane {
    std::array<unsigned char,32> cut{};
    int width=16, cursor=0;
};

static void updateLane(HWND grid, GainLane& lane) {
    wchar_t label[96];
    swprintf(label,96,L"Step %d of %d     Volume %d%% of track fader",lane.cursor+1,lane.width,100-lane.cut[lane.cursor]);
    SetDlgItemTextW(GetParent(grid),751,label);
    InvalidateRect(grid,nullptr,FALSE);
}

static LRESULT CALLBACK gainGrid(HWND grid,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data) {
    auto& lane=*reinterpret_cast<GainLane*>(data);
    if(msg==WM_GETDLGCODE)return DLGC_WANTARROWS;
    if(msg==WM_LBUTTONUP){if(GetCapture()==grid)ReleaseCapture();return 0;}
    if(msg==WM_LBUTTONDOWN || (msg==WM_MOUSEMOVE && GetCapture()==grid)){
        if(msg==WM_LBUTTONDOWN){SetFocus(grid);SetCapture(grid);}
        RECT rc;GetClientRect(grid,&rc);
        int current=std::clamp(int(GET_X_LPARAM(lp)*lane.width/std::max(1L,rc.right)),0,lane.width-1);
        int cut=std::clamp(int(GET_Y_LPARAM(lp)*100/std::max(1L,rc.bottom-1)),0,100);
        if(msg==WM_MOUSEMOVE && current!=lane.cursor){
            int from=lane.cursor,initial=lane.cut[from],delta=current>from?1:-1;
            for(int s=from+delta;s!=current;s+=delta)lane.cut[s]=(unsigned char)(initial+(cut-initial)*(s-from)/(current-from));
        }
        lane.cursor=current;lane.cut[current]=(unsigned char)cut;
    }else if(msg==WM_KEYDOWN){
        switch(wp){
        case VK_LEFT:lane.cursor=std::max(0,lane.cursor-1);break;
        case VK_RIGHT:lane.cursor=std::min(lane.width-1,lane.cursor+1);break;
        case VK_UP:lane.cut[lane.cursor]=(unsigned char)std::max(0,int(lane.cut[lane.cursor])-5);break;
        case VK_DOWN:lane.cut[lane.cursor]=(unsigned char)std::min(100,int(lane.cut[lane.cursor])+5);break;
        default:return DefSubclassProc(grid,msg,wp,lp);
        }
    }else return DefSubclassProc(grid,msg,wp,lp);
    updateLane(grid,lane);return 0;
}

static INT_PTR CALLBACK gainEditor(HWND dlg,UINT msg,WPARAM wp,LPARAM lp) {
    auto* lane=reinterpret_cast<GainLane*>(GetWindowLongPtrW(dlg,DWLP_USER));
    HWND grid=GetDlgItem(dlg,750);
    if(msg==WM_INITDIALOG){
        lane=reinterpret_cast<GainLane*>(lp);
        SetWindowLongPtrW(dlg,DWLP_USER,lp);
        auto& pat=g_proj.pat[g_proj.curPat];
        lane->width=4*g_proj.beats*pat.bars;lane->cut=pat.tr[g_sel].attenuation;
        std::wstring title=L"Track volume automation - ";title+=kKindName[g_sel];title+=L" / ";title+=wchar_t('A'+g_proj.curPat);
        SetWindowTextW(dlg,title.c_str());
        SetWindowSubclass(grid,gainGrid,1,(DWORD_PTR)lane);updateLane(grid,*lane);SetFocus(grid);return FALSE;
    }
    if(!lane)return FALSE;
    if(msg==WM_DRAWITEM && wp==750){
        auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        RECT rc=item.rcItem;fill(item.hDC,rc,C_PANEL);
        for(int i=0;i<lane->width;++i){
            RECT col={i*rc.right/lane->width,0,(i+1)*rc.right/lane->width-1,rc.bottom};
            fill(item.hDC,col,i%4==0?C_BEAT:C_CELL);
            RECT bar=col;bar.top=rc.bottom*lane->cut[i]/100;
            fill(item.hDC,bar,i==lane->cursor?C_CREAM:kKindColor[g_sel]);
            if(i==lane->cursor)FrameRect(item.hDC,&col,(HBRUSH)GetStockObject(WHITE_BRUSH));
        }
        return TRUE;
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)){EndDialog(dlg,IDCANCEL);return TRUE;}
    if(msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(wp);
    if(id>=752 && id<=754){
        for(int i=0;i<lane->width;++i){
            int ramp=i*100/(lane->width-1);
            lane->cut[i]=(unsigned char)(id==752?100-ramp:id==753?ramp:0);
        }
        updateLane(grid,*lane);return TRUE;
    }
    if(id==IDOK){
        pushUndo();EnterCriticalSection(&g_cs);
        g_proj.pat[g_proj.curPat].tr[g_sel].attenuation=lane->cut;
        LeaveCriticalSection(&g_cs);EndDialog(dlg,IDOK);return TRUE;
    }
    return FALSE;
}

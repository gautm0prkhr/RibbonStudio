// The dialog edits a draft order until Apply or Make independent commits it.
static int selectedPlacement(HWND dlg) {
    return (int)SendDlgItemMessageW(dlg,602,LB_GETCURSEL,0,0);
}

static bool draftOrder(HWND dlg, Arrangement& order) {
    wchar_t value[100]{};
    GetDlgItemTextW(dlg,601,value,100);
    return order.assign(value);
}

static void showPlacements(HWND dlg, const Arrangement& order, int selected) {
    std::wstring text(order.order,order.order+order.size);
    SetDlgItemTextW(dlg,601,text.c_str());
    SendDlgItemMessageW(dlg,602,LB_SETCURSEL,std::clamp(selected,0,order.size-1),0);
}

static bool emptyVariation(const Pattern& pat) {
    if(pat.bars!=1)return false;
    for(const auto& row:pat.tr) {
        if(row.steps || row.accents)return false;
        for(int step=0;step<32;++step){
            const auto& d=row.detail[step];
            if(row.off[step] || row.attenuation[step] || d.velocity || d.gate)return false;
            for(const auto& n:d.harmony)if(n.velocity)return false;
        }
    }
    return true;
}

static int freeVariation(const Project& p,const Arrangement& order) {
    for(int pat=4;pat<MAXPAT;++pat) {
        char letter=char('A'+pat);
        if(!strchr(order.order,letter) && !strchr(p.arrangement.order,letter) && emptyVariation(p.pat[pat]))return pat;
    }
    return -1;
}

static INT_PTR CALLBACK arrangementEditor(HWND dlg, UINT msg, WPARAM wp, LPARAM) {
    if(msg==WM_INITDIALOG){
        SendDlgItemMessageW(dlg,601,EM_SETLIMITTEXT,95,0);
        showPlacements(dlg,g_proj.arrangement,0);
        return TRUE;
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)){
        EndDialog(dlg,IDCANCEL);
        return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    int command=LOWORD(wp);
    Arrangement order;
    bool valid=draftOrder(dlg,order);
    int selected=selectedPlacement(dlg);
    if(command==601 && HIWORD(wp)==EN_CHANGE){
        SendDlgItemMessageW(dlg,602,LB_RESETCONTENT,0,0);
        if(valid){
            for(int i=0;i<order.size;++i){
                wchar_t label[60];
                int links=(int)std::count(order.order,order.order+order.size,order.order[i]);
                swprintf(label,60,L"%02d    Pattern %lc    %ls",i+1,wchar_t(order.order[i]),links>1?L"(linked)":L"");
                SendDlgItemMessageW(dlg,602,LB_ADDSTRING,0,(LPARAM)label);
            }
            SendDlgItemMessageW(dlg,602,LB_SETCURSEL,std::clamp(selected,0,order.size-1),0);
        }
        EnableWindow(GetDlgItem(dlg,IDOK),valid);
        for(int id=620;id<=624;++id)EnableWindow(GetDlgItem(dlg,id),valid);
        return TRUE;
    }
    if(!valid)return FALSE;
    if(command>=620 && command<=623 && selected>=0){
        std::string sequence=order.order;
        int next=selected;
        if(command==620 && selected>0){next--;std::swap(sequence[selected],sequence[next]);}
        if(command==621 && selected+1<order.size){next++;std::swap(sequence[selected],sequence[next]);}
        if(command==622 && order.size<32){next++;sequence.insert(next,1,sequence[selected]);}
        if(command==623 && order.size>1){sequence.erase(selected,1);next=std::min(selected,order.size-2);}
        order.assign(std::wstring(sequence.begin(),sequence.end()).c_str());
        showPlacements(dlg,order,next);
        return TRUE;
    }
    if(command!=IDOK && command!=624)return FALSE;
    int target=-1;
    if(command==624){
        if(selected<0)return TRUE;
        target=freeVariation(g_proj,order);
        if(target<0){
            MessageBoxW(dlg,L"All four variation slots E-H are in use. Remove an unused variation from the arrangement and clear its pattern before making a copy.",L"Variation slots",MB_ICONINFORMATION);
            return TRUE;
        }
    }
    pushUndo();
    EnterCriticalSection(&g_cs);
    if(target>=0){
        g_proj.pat[target]=g_proj.pat[order.pattern(selected)];
        order.order[selected]=char('A'+target);
        g_proj.curPat=target;
    }
    g_proj.arrangement=order;
    g_proj.songMode=true;
    g_songPosition=0;g_stepCursor=0;g_smpLeft=1;
    LeaveCriticalSection(&g_cs);
    EndDialog(dlg,IDOK);
    return TRUE;
}

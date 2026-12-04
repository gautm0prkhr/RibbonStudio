// Studio menus use native Windows controls for keyboard and screen-reader access.
#include <commctrl.h>
#ifdef _MSC_VER
#pragma comment(lib, "comctl32.lib")
#endif

static const int melodyVoices[] = { BASS, REESE, GLASS, LEAD, EP, PAD };
static const wchar_t* packNames[] = { L"Velvet Room", L"Neon Circuit", L"Glass Garden", L"Basement Drums" };

struct PackTimings {
    float drumTone, drumDecay, synthTone, synthDecay;
};

static void applyPack(Project& project, int index) {
    static const PackTimings packs[] = {
        { .58f, .40f, .48f, .72f }, { .78f, .32f, .84f, .48f },
        { .71f, .56f, .92f, .78f }, { .64f, .67f, .58f, .36f }
    };
    const auto& pack = packs[index];
    project.soundPack = index + 1;
    for (auto& track : project.ch) {
        const bool drum = isDrum(track.kind);
        track.tone = drum ? pack.drumTone : pack.synthTone;
        track.decay = drum ? pack.drumDecay : pack.synthDecay;
        if (track.kind == OPEN_HAT || track.kind == PAD) track.decay += .12f;
        if (track.kind == BASS || track.kind == KICK) track.tone -= .12f;
    }
}

// Extend a one-bar arrangement with its existing accompaniment. A shorter
// melody can subsequently occupy a single bar inside that arrangement.
static void writeMelody(Project& project, int channel, int length, int bars, unsigned seed) {
    Pattern& pattern = project.pat[project.curPat];
    int bar=project.beats*4;
    if (bars == 2 && pattern.bars == 1) {
        for (auto& row : pattern.tr) {
            row.steps=(row.steps&((1u<<bar)-1))*(1u+(1u<<bar));
            row.accents=(row.accents&((1u<<bar)-1))*(1u+(1u<<bar));
            std::copy_n(row.off,bar,row.off+bar);
            std::copy_n(row.detail,bar,row.detail+bar);
        }
        pattern.bars = 2;
    }
    PatternTrack& row = pattern.tr[channel];
    row = {};
    int pool[12], count = 0;
    const unsigned mask = effectiveNoteMask(project);
    for (int n = 0; n < 12; ++n) {
        int note = project.rootKey + n;
        if (mask & (1u << (note % 12))) pool[count++] = note;
    }
    auto random = [&]() { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
    const int span = (bar * bars * (1 << length)) / 4;
    int degree = 0;
    for (int s = 0; s < span;) {
        row.steps |= 1u << s;
        if (s % 4 == 0) row.accents |= 1u << s;
        row.off[s] = (signed char)pool[s + 3 >= span ? 0 : degree];
        degree = (degree + count + (int)(random() % 5) - 2) % count;
        if (degree < 0) degree += count;
        s += (channel == PAD ? 3 : 1) + (int)(random() % 3);
    }
}

static void populateCombo(HWND dialog, int id, const wchar_t* const* items, int count, int selected) {
    for (int i = 0; i < count; ++i)
        SendDlgItemMessageW(dialog, id, CB_ADDSTRING, 0, (LPARAM)items[i]);
    SendDlgItemMessageW(dialog, id, CB_SETCURSEL, selected, 0);
}

#include "editors.inl"
#include "producer.inl"
#include "workstation.inl"
static HMENU studioMenu() {
    HMENU root = CreateMenu();
    auto section = [&](const wchar_t* title) {
        HMENU sub = CreatePopupMenu();
        AppendMenuW(root, MF_POPUP, (UINT_PTR)sub, title);
        return sub;
    };
    producerMenus(root);
    HMENU tracks = section(L"&Tracks");
    for (int i = 0; i < MAXCH; ++i)
        AppendMenuW(tracks, MF_STRING, 3000 + i, kKindName[i]);
    HMENU create = section(L"&Create");
    AppendMenuW(create, MF_STRING, 3100, L"&Melody...");
    HMENU mix = section(L"&Mixer");
    AppendMenuW(mix,MF_STRING,3381,L"Load live master VST3 effect...");
    AppendMenuW(mix,MF_STRING,3382,L"Bypass live master VST3");
    AppendMenuW(mix,MF_STRING,3383,L"Remove live master VST3");
    AppendMenuW(mix, MF_STRING, 3360, L"Mixing console...");
    AppendMenuW(mix, MF_STRING, 3101, L"&Master effects...");
    AppendMenuW(mix,MF_STRING,3320,L"Selected track sends and drive...");
    HMENU packs = section(L"Sound &Packs");
    for (int i = 0; i < 4; ++i) AppendMenuW(packs, MF_STRING, 3200 + i, packNames[i]);
    HMENU help = section(L"&Help");
    AppendMenuW(help,MF_STRING,3384,L"Write a feedback note...");
    AppendMenuW(help, MF_STRING, 3102, L"&Optional support...");
    return root;
}

static INT_PTR CALLBACK melodyDialog(HWND dialog, UINT msg, WPARAM wp, LPARAM) {
    if (msg == WM_INITDIALOG) {
        const wchar_t* names[6];
        int selected = 0;
        for (int i = 0; i < 6; ++i) {
            names[i] = kKindName[melodyVoices[i]];
            if (g_sel == melodyVoices[i]) selected = i;
        }
        const wchar_t* lengths[] = { L"Short (quarter of region)", L"Medium (half of region)", L"Long (whole region)" };
        const wchar_t* bars[] = { L"1 bar", L"2 bars" };
        populateCombo(dialog, 401, names, 6, selected);
        populateCombo(dialog, 402, lengths, 3, 2);
        populateCombo(dialog, 403, bars, 2, g_proj.pat[g_proj.curPat].bars - 1);
        return TRUE;
    }
    if (msg == WM_COMMAND && LOWORD(wp) == IDOK) {
        auto choice = [&](int id) { return (int)SendDlgItemMessageW(dialog, id, CB_GETCURSEL, 0, 0); };
        g_sel = melodyVoices[choice(401)];
        pushUndo();
        EnterCriticalSection(&g_cs);
        writeMelody(g_proj, g_sel, choice(402), choice(403) + 1, GetTickCount());
        LeaveCriticalSection(&g_cs);
        setToast(L"Melody added to the current pattern");
        EndDialog(dialog, IDOK);
        return TRUE;
    }
    if ((msg == WM_COMMAND && LOWORD(wp) == IDCANCEL) || msg == WM_CLOSE) {
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

static float Project::* const busParameters[] = {
    &Project::filter, &Project::delayMix, &Project::reverbMix, &Project::punch, &Project::master
};

static INT_PTR CALLBACK mixerDialog(HWND dialog, UINT msg, WPARAM wp, LPARAM lp) {
    static float ChannelMix::* const trackParams[]={&ChannelMix::vol,&ChannelMix::drive,&ChannelMix::echoSend,&ChannelMix::spaceSend,&ChannelMix::tone};
    if (msg == WM_INITDIALOG) {
        SetWindowLongPtrW(dialog, DWLP_USER, lp?2:0);
        for (int i = 0; i < 5; ++i) {
            int value = (int)std::lround((lp?g_proj.ch[g_sel].*trackParams[i]:g_proj.*busParameters[i]) * 100);
            SendDlgItemMessageW(dialog, 501 + i, TBM_SETRANGE, TRUE, MAKELONG(0, 100));
            SendDlgItemMessageW(dialog, 501 + i, TBM_SETPOS, TRUE, value);
            SetDlgItemInt(dialog, 511 + i, value, FALSE);
        }
        return TRUE;
    }
    if (msg == WM_HSCROLL && lp) {
        int i = GetDlgCtrlID((HWND)lp) - 501;
        if (i < 0 || i >= 5) return FALSE;
        auto flags=GetWindowLongPtrW(dialog,DWLP_USER);
        if (!(flags&1)) {
            pushUndo();
            SetWindowLongPtrW(dialog, DWLP_USER, flags|1);
        }
        int value = (int)SendMessageW((HWND)lp, TBM_GETPOS, 0, 0);
        EnterCriticalSection(&g_cs);
        if(flags&2)g_proj.ch[g_sel].*trackParams[i]=value/100.f;
        else g_proj.*busParameters[i] = value / 100.f;
        LeaveCriticalSection(&g_cs);
        SetDlgItemInt(dialog, 511 + i, value, FALSE);
        return TRUE;
    }
    if ((msg == WM_COMMAND && (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL)) || msg == WM_CLOSE) {
        EndDialog(dialog, IDOK);
        return TRUE;
    }
    return FALSE;
}

static INT_PTR CALLBACK feedbackDialog(HWND dlg,UINT msg,WPARAM wp,LPARAM){
    if(msg==WM_INITDIALOG){
        wchar_t note[480];
        swprintf(note,480,L"Ribbon Studio 4.3 | %d BPM | %d-frame buffer\r\n\r\nWhat I tried\r\n\r\nWhat I expected\r\n\r\nWhat happened\r\n\r\nSteps to reproduce\r\n",g_proj.tempo,g_bufferFrames);
        SetDlgItemTextW(dlg,760,note);return TRUE;
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)){EndDialog(dlg,IDCANCEL);return TRUE;}
    if(msg!=WM_COMMAND || LOWORD(wp)!=IDOK)return FALSE;
    auto out=pickFile(dlg,true,L"Text file\0*.txt\0",L"txt",L"Save feedback note");
    if(out.empty())return TRUE;
    int size=GetWindowTextLengthW(GetDlgItem(dlg,760));
    std::vector<wchar_t> text(size+1);
    GetDlgItemTextW(dlg,760,text.data(),size+1);
    auto tmp=out+L".tmp."+std::to_wstring(GetCurrentProcessId());
    FILE* f=_wfopen(tmp.c_str(),L"w, ccs=UTF-8");
    bool ok=false;
    if(f){ok=fputws(text.data(),f)>=0;if(fclose(f)!=0)ok=false;}
    if(ok)ok=MoveFileExW(tmp.c_str(),out.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
    if(!ok){DeleteFileW(tmp.c_str());MessageBoxW(dlg,L"Choose another location to save your note.",L"Could not save feedback",MB_ICONWARNING);return TRUE;}
    EndDialog(dlg,IDOK);return TRUE;
}
static bool studioCommand(HWND hwnd, int command) {
    closePopover();
    if(command==3384){DialogBoxW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(210),hwnd,feedbackDialog);return true;}
    if(command==3320){DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(205),hwnd,mixerDialog,1);return true;}
    if (command >= 3000 && command < 3000 + MAXCH) {
        g_sel = command - 3000;
        previewChannelStep(g_sel, 0);
    } else if (command == 3100 || command == 3101) {
        bool melody = command == 3100;
        if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(melody ? 201 : 202),
                            hwnd, melody ? melodyDialog : mixerDialog, 0) == -1)
            MessageBoxW(hwnd, L"Could not open the studio controls.", L"Ribbon Studio", MB_ICONERROR);
    } else if (command >= 3200 && command < 3204) {
        pushUndo();
        EnterCriticalSection(&g_cs);
        applyPack(g_proj, command - 3200);
        LeaveCriticalSection(&g_cs);
        setToast(packNames[command - 3200]);
    } else if (command == 3102) {
        MessageBoxW(hwnd, L"You could help me get through life by gifting me any amount you wish.\n\n"
            L"Support is completely optional. Ribbon Studio and all its features are free to use.\n\n"
            L"Donations are currently closed.", L"Support Ribbon Studio", MB_OK | MB_ICONINFORMATION);
    } else return false;
    return true;
}

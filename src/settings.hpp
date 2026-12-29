#pragma once

// Storage classes from the BikeStash / Real Garages VI references in NOTICES.txt.
// This is the number of bag positions, independent of the size of one item.
struct Settings {
    static constexpr uint32_t classes[] = {
        0x5A35C197, 0xEFFB6D24, 0xA53B57A1, 0x141D3563, 0xF8C87D86
    };
    uint32_t stashSize=2, packDelayMs=1500;
    bool autoPack=true, removeEmptyBags=true, showBags=true, itemsWheel=true;
    bool showBagIcons=true, showStashValue=true, keepParked=true;
    bool invalid=false;

    uint32_t storageClass() const { return classes[stashSize/2-1]; }

    static Settings read(const wchar_t* path) {
        Settings s;
        if(!path || !*path) return s;
        auto number=[&](const wchar_t* name,uint32_t fallback,uint32_t low,uint32_t high,uint32_t step=1u) {
            wchar_t value[32]{};
            const DWORD n=GetPrivateProfileStringW(L"SaddleGear",name,L"",value,32,path);
            if(!n) return fallback;
            uint32_t result{};
            for(DWORD i=0;i<n;++i) {
                if(value[i]<L'0' || value[i]>L'9' || n>=31) { s.invalid=true; return fallback; }
                result=result*10+uint32_t(value[i]-L'0');
                if(result>high) { s.invalid=true; return fallback; }
            }
            if(result<low || result%step) { s.invalid=true; return fallback; }
            return result;
        };
        s.stashSize=number(L"StashSize",s.stashSize,2,10,2);
        s.packDelayMs=number(L"PackDelayMs",s.packDelayMs,500,10000);
        s.autoPack=number(L"AutoPack",1,0,1)!=0;
        s.removeEmptyBags=number(L"RemoveEmptyBags",1,0,1)!=0;
        s.showBags=number(L"ShowBags",1,0,1)!=0;
        s.itemsWheel=number(L"ItemsWheel",1,0,1)!=0;
        s.showBagIcons=number(L"ShowBagIcons",1,0,1)!=0;
        s.showStashValue=number(L"ShowStashValue",1,0,1)!=0;
        s.keepParked=number(L"KeepParked",1,0,1)!=0;
        return s;
    }
};

Settings settings;
HMODULE pluginModule{};
std::wstring iniFile;

// The loader can copy this ASI elsewhere. ViceHook stays in the mods folder.
// The early worker always exits before the script reads these values.
void readSettingsOnce() {
    if(!iniFile.empty()) return;
    iniFile=l10n::iniPath(L"SaddleGear");
    settings=Settings::read(iniFile.c_str());
}

// The standalone ASI embeds the exact INI from the ZIP. A user's edited file
// must survive upgrades. Only write on a supported build, outside DllMain.
bool ensureSettingsFile() {
    if(iniFile.empty()) return false;
    const auto res=FindResourceW(pluginModule,MAKEINTRESOURCEW(2),MAKEINTRESOURCEW(10));
    if(!res) return false;
    const auto bytes=SizeofResource(pluginModule,res);
    const auto data=LockResource(LoadResource(pluginModule,res));
    if(!data || !bytes) return false;
    HANDLE file=CreateFileW(iniFile.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE) return GetLastError()==ERROR_FILE_EXISTS;
    DWORD written{};
    const bool ok=WriteFile(file,data,bytes,&written,nullptr) && written==bytes;
    CloseHandle(file);
    return ok;
}

// Local read-only symbol inspection using the Visual Studio DIA SDK.
// No symbol-server connection, target process attachment or PDB redistribution.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dia2.h>
#include <cvconst.h>
#include <oleauto.h>
#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <algorithm>
#include <cwctype>
#include <cstring>
#include <climits>
#include <filesystem>

template<class T> struct Com {
    T* p=nullptr;
    ~Com(){if(p)p->Release();}
    T** out(){return &p;}
    T* operator->()const{return p;}
};
struct Bstr {
    BSTR value=nullptr;
    ~Bstr(){SysFreeString(value);}
    std::wstring str()const{return value?std::wstring(value,SysStringLen(value)):L"";}
};
bool contains(std::wstring name,const std::vector<std::wstring>& needles){
    std::transform(name.begin(),name.end(),name.begin(),[](wchar_t c){return std::towlower(c);});
    for(auto& n:needles)if(name.find(n)!=std::wstring::npos)return true;
    return false;
}
bool matchPdb(const wchar_t* exe,const GUID& guid,DWORD age){
    std::ifstream f(std::filesystem::path(exe),std::ios::binary|std::ios::ate);
    if(!f)return false;
    auto size=f.tellg();if(size<0||size>256*1024*1024)return false;
    std::vector<unsigned char> bytes(static_cast<size_t>(size));f.seekg(0);
    if(!f.read(reinterpret_cast<char*>(bytes.data()),size))return false;
    for(size_t i=0;i+24<bytes.size();++i){
        if(std::memcmp(bytes.data()+i,"RSDS",4))continue;
        GUID g{};DWORD a=0;
        std::memcpy(&g,bytes.data()+i+4,16);std::memcpy(&a,bytes.data()+i+20,4);
        if(IsEqualGUID(g,guid)&&a==age)return true;
    }
    return false;
}
int wmain(int argc,wchar_t** argv){
    if(argc<5){std::wcerr<<L"Usage: symbol_inventory DIA_DLL DEBUG_EXE PDB filter [filter ...]\n";return 2;}
    HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    if(FAILED(init))return 2;
    HMODULE dll=LoadLibraryW(argv[1]);
    if(!dll){std::wcerr<<L"DIA load failed "<<GetLastError()<<L"\n";return 2;}
    using GetFactory=HRESULT (STDAPICALLTYPE*)(REFCLSID,REFIID,void**);
    auto fn=reinterpret_cast<GetFactory>(GetProcAddress(dll,"DllGetClassObject"));
    if(!fn)return 2;
    Com<IClassFactory> factory;
    if(FAILED(fn(__uuidof(DiaSource),__uuidof(IClassFactory),reinterpret_cast<void**>(factory.out()))))return 2;
    Com<IDiaDataSource> source;
    if(FAILED(factory->CreateInstance(nullptr,__uuidof(IDiaDataSource),reinterpret_cast<void**>(source.out()))))return 2;
    HRESULT hr=source->loadDataFromPdb(argv[3]);
    if(FAILED(hr)){std::wcerr<<L"PDB load failed 0x"<<std::hex<<hr<<L"\n";return 2;}
    Com<IDiaSession> session;Com<IDiaSymbol> root;
    if(FAILED(source->openSession(session.out()))||FAILED(session->get_globalScope(root.out())))return 2;
    GUID guid{};DWORD age=0;
    if(FAILED(root->get_guid(&guid))||FAILED(root->get_age(&age))||!matchPdb(argv[2],guid,age)){
        std::wcerr<<L"Debug executable/PDB signature mismatch\n";return 2;
    }
    wchar_t gs[40]{};StringFromGUID2(guid,gs,40);std::wcout<<L"# PE/PDB signature matched "<<gs<<L" age="<<age<<L"\n";
    std::vector<std::wstring> needles;
    for(int i=4;i<argc;++i){
        std::wstring n=argv[i];std::transform(n.begin(),n.end(),n.begin(),[](wchar_t c){return std::towlower(c);});needles.push_back(n);
    }
    unsigned total=0;
    // Public symbols retain names and RVAs. Type records expose verified debug-layout member offsets.
    for(auto tag:{SymTagPublicSymbol,SymTagUDT}){
        Com<IDiaEnumSymbols> list;
        if(FAILED(root->findChildren(tag,nullptr,nsNone,list.out()))||!list.p)continue;
        for(;;){
            Com<IDiaSymbol> sym;ULONG got=0;
            if(FAILED(list->Next(1,sym.out(),&got))||!got)break;
            Bstr raw,undec;sym->get_name(&raw.value);
            if(tag==SymTagPublicSymbol)sym->get_undecoratedName(&undec.value);
            auto name=undec.value?undec.str():raw.str();
            if(!contains(name,needles))continue;
            DWORD rva=0;ULONGLONG length=0;
            sym->get_relativeVirtualAddress(&rva);sym->get_length(&length);
            if(tag==SymTagPublicSymbol){
                if(!rva)continue;
                std::wcout<<L"symbol\t"<<std::hex<<rva<<std::dec<<L"\t"<<length<<L"\t"<<name<<L"\n";++total;
            }else{
                std::wcout<<L"type\t"<<length<<L"\t"<<name<<L"\n";
                Com<IDiaEnumSymbols> members;
                if(SUCCEEDED(sym->findChildren(SymTagData,nullptr,nsNone,members.out()))&&members.p){
                    for(;;){Com<IDiaSymbol> member;ULONG n=0;if(FAILED(members->Next(1,member.out(),&n))||!n)break;
                        LONG offset=0;DWORD kind=0;Bstr field;
                        if(SUCCEEDED(member->get_dataKind(&kind))&&kind==DataIsMember&&SUCCEEDED(member->get_offset(&offset))&&SUCCEEDED(member->get_name(&field.value)))
                            std::wcout<<L"field\t"<<name<<L"\t"<<std::hex<<offset<<std::dec<<L"\t"<<field.str()<<L"\n";
                    }
                }
            }
        }
    }
    std::wcout<<L"# matched public symbols="<<total<<L"\n";
    return total?0:3;
}

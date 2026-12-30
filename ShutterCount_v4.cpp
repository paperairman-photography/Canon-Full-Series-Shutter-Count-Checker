#include <windows.h>
#include <initguid.h>
#include <objbase.h>
#include <propsys.h>
#include <portabledevicetypes.h>
#include <string>
#include <vector>

DECLARE_INTERFACE_(IDev, IUnknown) {
  STDMETHOD(QueryInterface)(REFIID, void**) PURE; STDMETHOD_(ULONG,AddRef)() PURE; STDMETHOD_(ULONG,Release)() PURE;
  STDMETHOD(Open)(LPCWSTR, IPortableDeviceValues*) PURE;
  STDMETHOD(SendCommand)(DWORD, IPortableDeviceValues*, IPortableDeviceValues**) PURE;
  STDMETHOD(Content)(void**) PURE; STDMETHOD(Capabilities)(void**) PURE;
  STDMETHOD(Cancel)(DWORD) PURE; STDMETHOD(Close)() PURE;
};
DECLARE_INTERFACE_(IMgr, IUnknown) {
  STDMETHOD(QueryInterface)(REFIID, void**) PURE; STDMETHOD_(ULONG,AddRef)() PURE; STDMETHOD_(ULONG,Release)() PURE;
  STDMETHOD(GetDevices)(LPWSTR*, DWORD*) PURE; STDMETHOD(RefreshDeviceList)() PURE;
  STDMETHOD(GetDeviceFriendlyName)(LPCWSTR, WCHAR*, DWORD*) PURE;
};
static GUID G(const wchar_t* s){ GUID g; CLSIDFromString(s,&g); return g; }
static GUID MTP, COMMON, VALUES, IVALUES, COLL, ICOLL;
static PROPERTYKEY K(const GUID& g, DWORD p){ PROPERTYKEY k; k.fmtid=g; k.pid=p; return k; }
template<class T> T* make(const GUID& c, const GUID& i){ T* p=0; CoCreateInstance(c,0,CLSCTX_INPROC_SERVER,i,(void**)&p); return p; }
typedef IPortableDeviceValues V;

static V* cmd(DWORD id){ V* v=make<V>(VALUES,IVALUES); v->SetGuidValue(K(COMMON,1001),MTP); v->SetUnsignedIntegerValue(K(COMMON,1002),id); return v; }
static HRESULT gHr, gDrv; static DWORD gResp;
static bool send(IDev* d, V* in, V** out){
  *out=0; HRESULT hr=d->SendCommand(0,in,out), inner=S_OK; in->Release(); gHr=hr; gDrv=S_OK; gResp=0;
  if(FAILED(hr)||!*out) return false;
  (*out)->GetErrorValue(K(COMMON,1003),&inner); gDrv=inner; (*out)->GetUnsignedIntegerValue(K(MTP,1003),&gResp); return SUCCEEDED(inner);
}
static void op(V* v, DWORD code, std::vector<DWORD> args){
  v->SetUnsignedIntegerValue(K(MTP,1001),code);
  IPortableDevicePropVariantCollection* c=make<IPortableDevicePropVariantCollection>(COLL,ICOLL);
  for(DWORD a:args){ PROPVARIANT p={}; p.vt=VT_UI4; p.ulVal=a; c->Add(&p); }
  v->SetIPortableDevicePropVariantCollectionValue(K(MTP,1002),c); c->Release();
}
static bool ok(V* r){ DWORD code=0; r->GetUnsignedIntegerValue(K(MTP,1003),&code); return code==0x2001; }
static bool simple(IDev* d, DWORD code, DWORD arg){
  V* v=cmd(12); op(v,code,{arg}); V* r; bool s=send(d,v,&r)&&ok(r); if(r) r->Release(); return s;
}
static std::vector<BYTE> readData(IDev* d, DWORD code){
  std::vector<BYTE> data; V* v=cmd(13); op(v,code,{}); V* r;
  if(!send(d,v,&r)){ if(r) r->Release(); return data; }
  LPWSTR ctx=0; ULONG total=0; r->GetStringValue(K(MTP,1006),&ctx); r->GetUnsignedIntegerValue(K(MTP,1007),&total); r->Release();
  if(!ctx) return data;
  if(total && total<8000000){
    std::vector<BYTE> buf(total);
    v=cmd(15); v->SetStringValue(K(MTP,1006),ctx); v->SetUnsignedIntegerValue(K(MTP,1008),total);
    v->SetBufferValue(K(MTP,1012),buf.data(),total);
    if(send(d,v,&r)){ BYTE* p=0; DWORD n=0; if(SUCCEEDED(r->GetBufferValue(K(MTP,1012),&p,&n))&&p){ data.assign(p,p+n); CoTaskMemFree(p); } }
    if(r) r->Release();
  }
  v=cmd(17); v->SetStringValue(K(MTP,1006),ctx); if(send(d,v,&r)){} if(r) r->Release();
  CoTaskMemFree(ctx); return data;
}
static std::wstring num(DWORD n){ return std::to_wstring(n); }
static std::wstring range(DWORD n){ return n<1000 ? L"up to "+num(n) : num(n-999)+L" to "+num(n); }
static std::wstring findCount(const std::vector<BYTE>& b){
  size_t i=0;
  while(i+8<=b.size()){
    DWORD size=*(const DWORD*)&b[i], type=*(const DWORD*)&b[i+4];
    if(size<8||size>b.size()-i||type==0) break;
    if(type==0xC189 && size>=16){
      DWORD prop=*(const DWORD*)&b[i+8];
      const DWORD* v=(const DWORD*)&b[i+12];
      if(prop==0xD1AC) return L"Shutter count: "+num(v[0]);
      if(prop==0xD167 && size>=28 && v[0]==16){
        DWORD lo=v[2]<v[3]?v[2]:v[3], hi=v[2]<v[3]?v[3]:v[2];
        return L"This camera only reports to the nearest 1,000.\nMechanical shutter: "+range(lo)+L"\nTotal releases: "+range(hi);
      }
    }
    i+=size;
  }
  return L"";
}
static std::wstring detail(const wchar_t* step){
  wchar_t t[160]; wsprintfW(t,L"\n%s: call %08X, driver %08X, camera %04X",step,(unsigned)gHr,(unsigned)gDrv,(unsigned)gResp); return t;
}
static std::wstring attempt(IDev* d, bool remote, std::wstring& log){
  const wchar_t* mode=remote?L"Remote mode":L"Basic mode";
  if(remote && !simple(d,0x9114,1)) log+=detail(L"Set remote mode");
  std::wstring result;
  if(simple(d,0x9115,1)){
    for(int i=0;i<15&&result.empty();i++){
      if(i==3) simple(d,0x9127,0xD167);   // never request 0xD1AC: it can hang newer bodies
      result=findCount(readData(d,0x9116)); Sleep(200);
    }
    if(result.empty()) log+=std::wstring(L"\n")+mode+L": connected, but no count reported";
    simple(d,0x9115,0);
  } else log+=detail(mode);
  if(remote) simple(d,0x9114,0);
  return result;
}
static std::wstring readCamera(IDev* d){
  std::wstring log, result=attempt(d,false,log);
  if(result.empty()) result=attempt(d,true,log);
  return result.empty() ? L"Could not read the count. Details (press Ctrl+C to copy):"+log : result;
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,LPWSTR,int){
  CoInitializeEx(0,COINIT_MULTITHREADED);
  MTP=G(L"{4D545058-1A2E-4106-A357-771E0819FC56}"); COMMON=G(L"{F0422A9C-5DC8-4440-B5BD-5DF28835658A}");
  VALUES=G(L"{0C15D503-D017-47CE-9016-7B3F978721CC}"); IVALUES=G(L"{6848F6F2-3155-4F86-B6F5-263EEEAB3143}");
  COLL=G(L"{08A99E2F-6D6D-4B80-AF5A-BAF2BCBE4CB9}"); ICOLL=G(L"{89B2E422-4F1B-4316-BCEF-A44AFEA83EB3}");
  for(;;){
    std::wstring msg;
    IMgr* m=make<IMgr>(G(L"{0AF10CEC-2ECD-4B92-9581-34F6AE0637F3}"),G(L"{A1567595-4C2F-4574-A6FA-ECEF917B9A40}"));
    DWORD count=0; if(m) m->GetDevices(0,&count);
    std::vector<LPWSTR> ids(count,nullptr); if(count) m->GetDevices(ids.data(),&count);
    for(DWORD i=0;i<count;i++){
      WCHAR name[256]=L""; DWORD len=256; m->GetDeviceFriendlyName(ids[i],name,&len);
      std::wstring id=ids[i]; CharLowerW(&id[0]);
      if(id.find(L"vid_04a9")!=std::wstring::npos){
        IDev* d=make<IDev>(G(L"{F7C0039A-4762-488A-B4B3-760EF9A1BA9B}"),G(L"{625E2DF8-6392-4CF0-9AD1-3CFA5F17775C}"));
        V* info=make<V>(VALUES,IVALUES);
        if(d && SUCCEEDED(d->Open(ids[i],info))){ msg+=std::wstring(name)+L"\n"+readCamera(d)+L"\n"; d->Close(); }
        else msg+=L"Found a Canon camera but could not open it.\n";
        info->Release(); if(d) d->Release();
      }
      CoTaskMemFree(ids[i]);
    }
    if(m) m->Release();
    if(msg.empty()) msg=L"No Canon camera found. Connect it by USB and switch it on.";
    if(MessageBoxW(0,msg.c_str(),L"Canon Shutter Count",MB_RETRYCANCEL)!=IDRETRY) break;
  }
  CoUninitialize(); return 0;
}

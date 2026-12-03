#pragma once
#include "native_title_zip.h"
#include <map>
struct ReportMargins {long left=0,right=0,top=0,bottom=0,header=0,footer=0,gutter=0;};
inline std::wstring ReportDate(const std::wstring& input,const SYSTEMTIME& now){
 if(input.empty()||input==L"오늘"||input==L"{{오늘}}")return std::to_wstring(now.wYear)+L". "+std::to_wstring(now.wMonth)+L". "+std::to_wstring(now.wDay)+L".";
 std::wsmatch m;int year=0,month=0,day=0;
 static const std::wregex separated(LR"(^\s*(\d{4})\s*(?:년|[.\-/])\s*(\d{1,2})\s*(?:월|[.\-/])\s*(\d{1,2})\s*(?:일|[.])?\s*$)");
 static const std::wregex compact(LR"(^(\d{6}|\d{8})$)");
 if(std::regex_match(input,m,separated)){year=std::stoi(m[1]);month=std::stoi(m[2]);day=std::stoi(m[3]);}
 else if(std::regex_match(input,m,compact)){auto s=m[1].str();size_t n=s.size()==6?2:4;year=std::stoi(s.substr(0,n));if(n==2)year+=year<=49?2000:1900;month=std::stoi(s.substr(n,2));day=std::stoi(s.substr(n+2,2));}
 else return input;
 int days[]={0,31,28,31,30,31,30,31,31,30,31,30,31};if(year%4==0&&(year%100!=0||year%400==0))days[2]=29;
 if(year<1||month<1||month>12||day<1||day>days[month])return input;
 return std::to_wstring(year)+L". "+std::to_wstring(month)+L". "+std::to_wstring(day)+L".";
}
namespace titlezip {
bool readReportMargins(const std::string& content,ReportMargins& margins){
 std::wstring w=wide(content);CComPtr<IXMLDOMDocument> doc;if(FAILED(doc.CoCreateInstance(__uuidof(DOMDocument60))))return false;
 doc->put_async(VARIANT_FALSE);doc->put_resolveExternals(VARIANT_FALSE);doc->put_validateOnParse(VARIANT_FALSE);VARIANT_BOOL valid=VARIANT_FALSE;
 if(FAILED(doc->loadXML(CComBSTR((int)w.size(),w.data()),&valid))||valid!=VARIANT_TRUE)return false;
 CComPtr<IXMLDOMNode> node;if(FAILED(doc->selectSingleNode(CComBSTR(L"//*[local-name()='pagePr']/*[local-name()='margin']"),&node))||!node)return false;
 CComPtr<IXMLDOMNamedNodeMap> attrs;if(FAILED(node->get_attributes(&attrs))||!attrs)return false;
 auto get=[&](LPCWSTR name,long& result){CComPtr<IXMLDOMNode> attr;if(FAILED(attrs->getNamedItem(CComBSTR(name),&attr))||!attr)return false;CComVariant v;if(FAILED(attr->get_nodeValue(&v))||FAILED(v.ChangeType(VT_I4))||v.lVal<0)return false;result=v.lVal;return true;};
 return get(L"left",margins.left)&&get(L"right",margins.right)&&get(L"top",margins.top)&&get(L"bottom",margins.bottom)&&get(L"header",margins.header)&&get(L"footer",margins.footer)&&get(L"gutter",margins.gutter);
}
bool buildReport(const std::wstring& path,const std::wstring& output,const std::map<std::wstring,std::wstring>& fields,ReportMargins& margins,std::wstring& reason){
 try{
  std::ifstream file(path,std::ios::binary);if(!file){reason=L"양식 파일을 열 수 없습니다.";return false;}Bytes in((std::istreambuf_iterator<char>(file)),{});if(in.size()<22||in.size()>64*1024*1024)throw std::runtime_error("zip size");
  size_t eocd=std::string::npos,first=in.size()>65557?in.size()-65557:0;for(size_t p=in.size()-22;;--p){if(u32(in,p)==0x06054b50&&p+22+u16(in,p+20)==in.size()){eocd=p;break;}if(p==first)break;}if(eocd==std::string::npos||u16(in,eocd+4)||u16(in,eocd+6)||u16(in,eocd+8)!=u16(in,eocd+10))throw std::runtime_error("zip directory");
  uint16_t count=u16(in,eocd+10);uint32_t directorySize=u32(in,eocd+12),directoryOffset=u32(in,eocd+16);if(directoryOffset>eocd||directorySize!=eocd-directoryOffset||count==0xffff||directoryOffset==0xffffffffu)throw std::runtime_error("zip64");std::vector<Entry> entries;size_t p=directoryOffset;bool sectionFound=false,titleFound=false;for(unsigned i=0;i<count;i++){if(u32(in,p)!=0x02014b50||p+46>eocd)throw std::runtime_error("central header");Entry e;e.central=p;e.flags=u16(in,p+8);e.method=u16(in,p+10);e.checksum=u32(in,p+16);e.compressed=u32(in,p+20);e.size=u32(in,p+24);uint16_t n=u16(in,p+28),extra=u16(in,p+30),comment=u16(in,p+32);size_t len=46u+n+extra+comment;if(len>eocd-p||e.compressed==0xffffffffu||e.size==0xffffffffu||u16(in,p+34)!=0||(e.flags&1))throw std::runtime_error("unsupported zip");e.centralLen=(uint16_t)0;if(len>65535)throw std::runtime_error("zip entry");e.centralLen=(uint16_t)len;e.name.assign((const char*)&in[p+46],n);e.local=u32(in,p+42);if(e.local+30>directoryOffset||u32(in,e.local)!=0x04034b50)throw std::runtime_error("local header");size_t localLen=30u+u16(in,e.local+26)+u16(in,e.local+28);if(localLen>65535||e.local+localLen>directoryOffset||e.compressed>directoryOffset-(e.local+localLen))throw std::runtime_error("zip data");e.localLen=(uint16_t)localLen;e.data=e.local+localLen;entries.push_back(e);p+=len;}if(p!=eocd)throw std::runtime_error("central size");
  Bytes out,central;Zlib z;for(const auto& e:entries){bool xml=e.name.size()>=4&&e.name.compare(e.name.size()-4,4,".xml")==0;bool preview=e.name=="Preview/PrvText.txt",section=e.name=="Contents/section0.xml";Bytes data;bool change=xml||preview;if(change){if(e.size>64*1024*1024)throw std::runtime_error("entry too large");if(e.method==0){if(e.compressed!=e.size)throw std::runtime_error("stored size");data.assign(in.begin()+e.data,in.begin()+e.data+e.compressed);}else if(e.method==8){if(!z.unpack(in,e.data,e.compressed,e.size,data)){reason=L"한글 압축 라이브러리로 양식을 읽지 못했습니다.";return false;}}else throw std::runtime_error("compression");if(crc(data)!=e.checksum)throw std::runtime_error("crc");std::string text(data.begin(),data.end());if(section){if(!readReportMargins(text,margins))return false;sectionFound=true;}for(const auto& field:fields){bool found=replace(text,utf8(field.first),xml?escape(utf8(field.second)):utf8(field.second));if(section&&found&&(field.first==L"{{제목}}"||field.first==L"{{문서제목}}"))titleFound=true;}data.assign(text.begin(),text.end());}
   size_t newOffset=out.size();append(out,in,e.local,e.localLen);append(central,in,e.central,e.centralLen);size_t cp=central.size()-e.centralLen;put32(central,cp+42,(uint32_t)newOffset);if(change){uint32_t c=crc(data),size=(uint32_t)data.size();put16(out,newOffset+6,e.flags&~8);put16(out,newOffset+8,0);put32(out,newOffset+14,c);put32(out,newOffset+18,size);put32(out,newOffset+22,size);put16(central,cp+8,e.flags&~8);put16(central,cp+10,0);put32(central,cp+16,c);put32(central,cp+20,size);put32(central,cp+24,size);out.insert(out.end(),data.begin(),data.end());}else{append(out,in,e.data,e.compressed);if(e.flags&8){size_t descriptor=e.data+e.compressed;size_t n=(u32(in,descriptor)==0x08074b50)?16:12;append(out,in,descriptor,n);}}
  }
  if(!fields.empty()&&!titleFound){reason=L"양식에 제목 표식이 없습니다.";return false;}if(!sectionFound){reason=L"양식에 문서 본문이 없습니다.";return false;}uint32_t offset=(uint32_t)out.size();out.insert(out.end(),central.begin(),central.end());size_t end=out.size();append(out,in,eocd,in.size()-eocd);put32(out,end+12,(uint32_t)central.size());put32(out,end+16,offset);
  HANDLE dest=CreateFileW(output.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);if(dest==INVALID_HANDLE_VALUE){reason=L"임시 양식을 만들 수 없습니다.";return false;}DWORD wrote=0;bool ok=WriteFile(dest,out.data(),(DWORD)out.size(),&wrote,nullptr)&&wrote==out.size();CloseHandle(dest);if(!ok){DeleteFileW(output.c_str());reason=L"임시 양식 저장에 실패했습니다.";return false;}return true;
 }catch(...){if(reason.empty())reason=L"지원하지 않거나 손상된 HWPX 양식입니다.";return false;}
}
}

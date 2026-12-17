#include <iomanip>
// Steam x86 only. See docs/bf2-player.md for the source mapping.
// Only local observations leave the probe. No addresses are exported.
namespace bf2 {
struct Snapshot {
    DWORD character = 0, unit = 0;
    int id = -1;
    const char* state = "unavailable";
};
template<class Read> Snapshot lookup(DWORD base, Read read) {
    DWORD views{}, table{}, unit{}, vehicle{}, remote{}, owner{};
    int index{}, limit{}, id{}, ownerId{};
    if (!read(base + 0x3e668c, views) || views != 1 ||
        !read(base + 0x1ba3d58, index) || !read(base + 0x1a30330, limit) ||
        !read(base + 0x1a30334, table)) return {};
    if (!table || index < 0) return {0,0,-1,"no-player"};
    if (index >= limit || table % 4 || table < 65536) return {};
    const uint64_t address = uint64_t(table) + uint64_t(index) * 0x1b0;
    if (address > UINT32_MAX - 0x1b0) return {};
    const DWORD c = static_cast<DWORD>(address);
    if (!read(c + 0x130, id) || id != index || !read(c + 0x148, unit) ||
        !read(c + 0x14c, vehicle) || !read(c + 0x150, remote)) return {};
    if (remote || vehicle) return {c,0,id,remote ? "remote" : "vehicle"};
    if (!unit) return {c,0,id,"no-unit"};
    if (unit < 65536 || unit % 4 || unit > UINT32_MAX - 0xd8 ||
        !read(unit + 0xcc, owner) || owner != c ||
        !read(unit + 0xd4, ownerId) || ownerId != index) return {};
    return {c,unit,id,"owned-unit"};
}

using Matrix = std::array<float,16>;
bool validMatrix(const Matrix& m) {
    for (float v : m) if (!std::isfinite(v)) return false;
    for (int i : {0,4,8}) {
        if (std::abs(m[i+3]) > 0.001f) return false;
        for (int j=i; j<=8; j+=4) {
            double dot=0;
            for (int k=0; k<3; ++k) dot+=double(m[i+k])*m[j+k];
            if (std::abs(dot-(i==j ? 1.0 : 0.0)) > 0.02) return false;
        }
    }
    const float det=m[0]*(m[5]*m[10]-m[6]*m[9])-m[1]*(m[4]*m[10]-m[6]*m[8])
                    +m[2]*(m[4]*m[9]-m[5]*m[8]);
    return det>0 && std::abs(m[15]-1)<0.001f && std::hypot(m[8],m[10])>0.001f;
}
double yaw(const Matrix& m) { return std::atan2(double(m[8]),double(m[10])); }

template<class Read> bool soldierPose(DWORD base, DWORD unit, Matrix& m, Read read) {
    if (unit < 0x10240) return false;
    const DWORD entity=unit-0x240;
    DWORD entityType{}, unitType{}, collisionType{};
    // GetMatrix uses the CollisionObject subobject at +0xc. The constructor
    // writes four matrix rows starting at +0xf0 from the full soldier.
    return read(entity,entityType) && entityType==base+0x39d114 &&
        read(unit,unitType) && unitType==base+0x39cf2c &&
        read(entity+0xc,collisionType) && collisionType==base+0x39d250 &&
        read(entity+0xf0,m) && validMatrix(m);
}

void emitPose(const Matrix& m) {
    auto vector = [&](int i) {
        std::wcout << L"[" << m[i] << L"," << m[i+1] << L"," << m[i+2] << L"]";
    };
    std::wcout << std::setprecision(9) << L"{\"space\":\"bf2-native\",\"position\":";
    vector(12);
    std::wcout << L",\"xAxis\":"; vector(0);
    std::wcout << L",\"up\":"; vector(4);
    std::wcout << L",\"forward\":"; vector(8);
    std::wcout << L",\"yawRad\":" << yaw(m) << L"}";
}

// RedCamera from CameraManager view zero. Read matrix and lens together.
struct Camera {
    Matrix world{}, inverse{}, projection{}, viewProjection{};
    float nearPlane{}, farPlane{}, baseWidth{}, baseHeight{}, zoom{}, width{}, height{};
    double heading() const { return std::atan2(-double(world[8]),-double(world[10])); }
    double pitch() const { return std::atan2(-double(world[9]),std::hypot(double(world[8]),double(world[10]))); }
    bool valid() const {
        if (!validMatrix(world)) return false;
        for (float f : {nearPlane,farPlane,baseWidth,baseHeight,zoom,width,height})
            if (!std::isfinite(f) || f<=0) return false;
        return farPlane>nearPlane &&
            std::abs(width*zoom/baseWidth-1)<0.001f && std::abs(height*zoom/baseHeight-1)<0.001f &&
            std::abs(projection[0]*width-1)<0.001f && std::abs(projection[5]*height-1)<0.001f;
    }
};
static_assert(sizeof(Camera)==0x11c);

template<class Read> DWORD activeView(DWORD base, Read read) {
    DWORD mgr{},type{},count{},camera{};
    if (!read(base+0x1a30324,mgr) || mgr<65536 || mgr>UINT32_MAX-0x28 || mgr%4 ||
        !read(mgr,type) || type!=base+0x3970c8 || !read(mgr+0x1c,count) || count!=1 ||
        !read(mgr+0x24,camera) || camera<65536 || camera>UINT32_MAX-0x14c || camera%4) return 0;
    return camera;
}

void emitCamera(const Camera& c) {
    const auto& m=c.world;
    std::wcout << std::setprecision(9) << L"{\"space\":\"bf2-native\",\"position\":["
        << m[12] << L"," << m[13] << L"," << m[14] << L"],\"forward\":["
        << -m[8] << L"," << -m[9] << L"," << -m[10] << L"],\"up\":["
        << m[4] << L"," << m[5] << L"," << m[6] << L"],\"yawRad\":" << c.heading()
        << L",\"pitchRad\":" << c.pitch() << L",\"horizontalFovRad\":" << 2*std::atan(double(c.width))
        << L",\"verticalFovRad\":" << 2*std::atan(double(c.height)) << L",\"zoom\":" << c.zoom << L"}";
}

bool fixture() {
    Matrix m={0,0,-1,0, 0,1,0,0, 1,0,0,0, 12,-4,30,1};
    if (!validMatrix(m) || std::abs(yaw(m)-1.570796327)>1e-6) return false;
    Camera c{};
    c.world=m; c.nearPlane=0.5f; c.farPlane=75;
    c.baseWidth=1; c.baseHeight=0.5f; c.zoom=2; c.width=0.5f; c.height=0.25f;
    c.projection[0]=2; c.projection[5]=4;
    if (!c.valid() || std::abs(c.heading()+1.570796327)>1e-6 || c.pitch()!=0) return false;
    c.world={1,0,0,0, 0,0.8f,0.6f,0, 0,-0.6f,0.8f,0, 1,2,3,1};
    if (!c.valid() || std::abs(c.pitch()-0.643501109)>1e-6) return false;
    c.projection[5]=2;
    if (c.valid()) return false;
    m[2]=1;
    if (validMatrix(m)) return false;
    m[2]=-1; m[12]=NAN;
    if (validMatrix(m)) return false;
    DWORD unit = 0x30000, owner = 0x201b0, vehicle = 0;
    int id = 1;
    auto read = [&](DWORD a, auto& out) {
        switch(a) {
        case 0x3e668c: case 0x1ba3d58: case 0x202e0: out=1; break;
        case 0x1a30330: out=2; break;
        case 0x1a30334: out=0x20000; break;
        case 0x202f8: out=unit; break;
        case 0x202fc: out=vehicle; break;
        case 0x20300: out=0; break;
        case 0x300cc: out=owner; break;
        case 0x300d4: out=id; break;
        default: return false;
        }
        return true;
    };
    if (lookup(0,read).unit != unit) return false;
    id=2;
    if (lookup(0,read).character) return false;
    id=1; owner=0;
    if (lookup(0,read).character) return false;
    owner=0x201b0; vehicle=1;
    if (lookup(0,read).unit) return false;
    vehicle=0; unit=0;
    return std::string(lookup(0,read).state) == "no-unit";
}

int watch(HANDLE process, DWORD base) {
    auto read = [&](DWORD a, auto& out) { return readExact(process,a,out); };
    const auto start = GetTickCount64();
    DWORD previousCharacter=0, previousUnit=0;
    unsigned characterEpoch=0, unitEpoch=0;
    bool observed=false;
    wchar_t mode[2]{};
    const bool continuous=GetEnvironmentVariableW(L"EB_FUSION",mode,2)==1 && mode[0]==L'1';
    for (unsigned i=0; continuous || i<1200; ++i) {
        DWORD status{}; if (!GetExitCodeProcess(process,&status) || status!=STILL_ACTIVE) return 3;
        auto s=lookup(base,read);
        Matrix m{};
        const bool valid=soldierPose(base,s.unit,m,read);
        Camera camera{};
        const DWORD view=activeView(base,read);
        const bool cameraValid=view && read(view+0x30,camera) && camera.valid() && activeView(base,read)==view;
        const auto check=lookup(base,read);
        if (s.character!=check.character || s.unit!=check.unit || s.id!=check.id ||
            std::string(s.state)!=check.state) s={};
        if (s.character && s.character!=previousCharacter) ++characterEpoch;
        if (s.unit && (s.unit!=previousUnit || s.character!=previousCharacter)) ++unitEpoch;
        previousCharacter=s.character;
        previousUnit=s.unit;
        observed |= s.character!=0 || cameraValid;
        std::wcout << L"{\"seq\":" << i << L",\"elapsedMs\":" << GetTickCount64()-start
          << L",\"state\":\"" << s.state << L"\",\"playerId\":" << s.id
          << L",\"characterEpoch\":" << (s.character?characterEpoch:0)
          << L",\"unitEpoch\":" << (s.unit?unitEpoch:0) << L",\"pose\":";
        if (s.unit && valid) emitPose(m);
        else std::wcout << L"null";
        std::wcout << L",\"camera\":";
        if (cameraValid) emitCamera(camera);
        else std::wcout << L"null";
        std::wcout << L"}" << std::endl;
        if (!std::wcout) return 4;
        Sleep(50);
    }
    return observed ? 0 : 3;
}
}

#include <osg/io_utils>
#include <osg/Version>
#include <osg/Geometry>
#include <osg/Geode>
#include <osg/PagedLOD>
#include <osg/MatrixTransform>
#include <osgDB/fstream>
#include <laszip/laszip_api.h>
#include <iostream>
#include <mutex>
#include <locale>
#include <codecvt>
#include <Windows.h>

#include "ReaderWriterEPT_Setting.h"


//读取点云时，点坐标是否加上偏移量
bool g_isAddOffset = true;
extern osg::LOD::RangeMode& g_RangeMode;
extern double& g_MinimumExpiryTime;
extern std::map<int, float>& g_levelToLodRangeMin;
extern std::map<int, float>& g_levelToLodRangeMax;

namespace UFReadEpt
{
    std::once_flag g_initUFReadEptFlag;

    extern void initUFReadEpt_step2(const double& MinimumExpiryTime,
                                    const PagedLodRangeMode& RangeMode,
                                    const std::map<int, float>& levelToLodRangeMin,
                                    const std::map<int, float>& levelToLodRangeMax);

    void initUFReadEpt(const double& MinimumExpiryTime,
                       const bool& isAddOffset,
                       const PagedLodRangeMode& RangeMode,
                       const std::map<int, float>& levelToLodRangeMin,
                       const std::map<int, float>& levelToLodRangeMax)
    {
        std::call_once(g_initUFReadEptFlag,
            [&RangeMode, &isAddOffset, &MinimumExpiryTime, &levelToLodRangeMin, &levelToLodRangeMax]()
            {
                g_isAddOffset = isAddOffset;
                initUFReadEpt_step2(MinimumExpiryTime, RangeMode, levelToLodRangeMin, levelToLodRangeMax);
            });
    }
}

bool isUtf8(const std::string& str) {
    int bytesInChar = 0;
    for (unsigned char ch : str) {
        if (ch < 128) { // ASCII character.
            if (bytesInChar) return false; // Previous character had missing bytes.
        }
        else if (ch < 192) { // Continuation of a character.
            if (--bytesInChar < 0) return false; // Too many continuations.
        }
        else if (ch < 224) bytesInChar = 1; // Start of 2-byte character.
        else if (ch < 240) bytesInChar = 2; // Start of 3-byte character.
        else if (ch < 248) bytesInChar = 3; // Start of 4-byte character.
        else return false; // Invalid character.
    }
    return bytesInChar == 0;
}

std::string GBKToUTF8(const std::string& strGBK)
{
    int len = MultiByteToWideChar(CP_ACP, 0, strGBK.c_str(), -1, NULL, 0);
    wchar_t* wszUTF8 = new wchar_t[len + 1];
    memset(wszUTF8, 0, len * 2 + 2);
    MultiByteToWideChar(CP_ACP, 0, strGBK.c_str(), -1, wszUTF8, len);

    len = WideCharToMultiByte(CP_UTF8, 0, wszUTF8, -1, NULL, 0, NULL, NULL);
    char* szUTF8 = new char[len + 1];
    memset(szUTF8, 0, len + 1);
    WideCharToMultiByte(CP_UTF8, 0, wszUTF8, -1, szUTF8, len, NULL, NULL);

    std::string strOutUTF8 = szUTF8;
    delete[]szUTF8;
    delete[]wszUTF8;
    return strOutUTF8;
}

std::string UTF8ToGBK(const std::string& utf8Data)
{
    std::wstring_convert<std::codecvt_utf8<wchar_t>> conv;
    std::wstring wString = conv.from_bytes(utf8Data);    // utf-8 => wstring

    std::wstring_convert<std::codecvt< wchar_t, char, std::mbstate_t>>
        convert(new std::codecvt< wchar_t, char, std::mbstate_t>("CHS"));
    std::string str = convert.to_bytes(wString);     // wstring => string

    return str;
}

osg::Node* readNodeFromUnityPoint(const std::string& file, float invR)
{
    osgDB::ifstream in(file.c_str(), std::ios::in | std::ios::binary);
    if (!in) return NULL;
    
    double bounds[6] = { 0.0 }; in.read((char*)bounds, sizeof(double) * 6);
    size_t numPoints = 0; in.read((char*)&numPoints, sizeof(size_t));
    if (numPoints == 0) return NULL;
    
    std::vector<float> vertices(numPoints * 3), normals(numPoints * 3), colors(numPoints * 4);
    std::vector<unsigned int> idList(numPoints);
    int mode = 0; in.read((char*)&mode, sizeof(int));
    
    in.read((char*)&(idList[0]), sizeof(unsigned int) * idList.size());
    in.read((char*)&(vertices[0]), sizeof(float) * vertices.size());
    if (mode & 0x2) in.read((char*)&(normals[0]), sizeof(float) * normals.size());
    if (mode & 0x1) in.read((char*)&(colors[0]), sizeof(float) * colors.size());
    
    osg::ref_ptr<osg::Vec3Array> va = new osg::Vec3Array(numPoints, (osg::Vec3f*)&(vertices[0]));
    osg::ref_ptr<osg::Vec4Array> ca = (mode & 0x1) ? new osg::Vec4Array(numPoints, (osg::Vec4f*)&(colors[0])) : NULL;
    osg::ref_ptr<osg::Vec3Array> na = (mode & 0x2) ? new osg::Vec3Array(numPoints, (osg::Vec3f*)&(normals[0])) : NULL;
    for (int i = 0; i < numPoints; ++i) if (ca) (*ca)[i] = (*ca)[i] * invR;
    in.close();
    
    osg::ref_ptr<osg::Geometry> geom = new osg::Geometry;
    geom->setName(file);
    geom->setVertexArray(va.get());
#if OSG_VERSION_GREATER_THAN(3, 1, 8)
    if (ca.get()) { geom->setColorArray(ca.get(), osg::Array::BIND_PER_VERTEX); }
    if (na.get()) { geom->setNormalArray(na.get(), osg::Array::BIND_PER_VERTEX); }
#else
    if (ca.get()) { geom->setColorArray(ca.get()); geom->setColorBinding(osg::Geometry::BIND_PER_VERTEX); }
    if (na.get()) { geom->setNormalArray(na.get()); geom->setNormalBinding(osg::Geometry::BIND_PER_VERTEX); }
#endif
    geom->addPrimitiveSet(new osg::DrawArrays(GL_POINTS, 0, numPoints));
    
    osg::ref_ptr<osg::Geode> geode = new osg::Geode;
    geode->addDrawable(geom.get());
    
    osg::ref_ptr<osg::MatrixTransform> mt = new osg::MatrixTransform;
    mt->addChild(geode.get());
    return mt.release();
}

osg::Node* readNodeFromLaz(const std::string& file, float invR)
{
    std::string fileUtf8 = file;
    laszip_POINTER laszipReader;
    if (laszip_create(&laszipReader))
    {
        OSG_NOTICE << "Can't create laszip reader for " << fileUtf8 << std::endl;
        return NULL;
    }
    
    laszip_BOOL isCompressed = 0;

    //laszip_open_reader的第二个参数如果有中文字符，必须是utf8编码
    //if (laszip_open_reader(laszipReader, file.c_str(), &isCompressed))
    if (!isUtf8(fileUtf8))
        fileUtf8 = GBKToUTF8(fileUtf8);
    if (laszip_open_reader(laszipReader, fileUtf8.c_str(), &isCompressed))
    {
        char* msg = NULL; laszip_get_error(laszipReader, &msg);
        OSG_NOTICE << "Can't open reader for " << file << ": " << msg << std::endl;
        return NULL;
    }
    
    laszip_header* header = NULL;
    if (laszip_get_header_pointer(laszipReader, &header))
    {
        OSG_NOTICE << "Can't get header for " << fileUtf8 << std::endl;
        return NULL;
    }
    
    laszip_I64 numPoints = (header->number_of_point_records ? header->number_of_point_records : header->extended_number_of_point_records);
    osg::Vec3d offset(header->x_offset, header->y_offset, header->z_offset);
    osg::Vec3d scale(header->x_scale_factor, header->y_scale_factor, header->z_scale_factor);
    osg::ref_ptr<osg::Vec3Array> va = new osg::Vec3Array(numPoints);
    osg::ref_ptr<osg::Vec4Array> ca = new osg::Vec4Array(numPoints);
    osg::ref_ptr<osg::Vec3Array> na = new osg::Vec3Array(numPoints);
    
    laszip_point* point = NULL;
    for (int i = 0; i < numPoints; ++i)
    {
        laszip_read_point(laszipReader);
        laszip_get_point_pointer(laszipReader, &point);

        //读取的坐标是否加上偏移量
        if(g_isAddOffset)
            (*va)[i] = osg::Vec3(point->X * scale[0] + offset[0], point->Y * scale[1] + offset[1], point->Z * scale[2] + offset[2]);
        else
            (*va)[i] = osg::Vec3(point->X * scale[0], point->Y * scale[1], point->Z * scale[2]);

        (*ca)[i] = osg::Vec4((float)point->rgb[0] * invR, (float)point->rgb[1] * invR,
                             (float)point->rgb[2] * invR, 1.0f);
        if (na.valid())
        {
            if (point->extra_bytes != NULL && point->num_extra_bytes >= 12)
            {
                (*na)[i] = osg::Vec3(*(float*)&(point->extra_bytes[0]), *(float*)&(point->extra_bytes[4]),
                                     *(float*)&(point->extra_bytes[8]));
            }
            else na = NULL;
        }
    }
    laszip_close_reader(laszipReader);
    
    osg::ref_ptr<osg::Geometry> geom = new osg::Geometry;
    //geom->setName(file);
    geom->setUseDisplayList(false);
    geom->setUseVertexBufferObjects(true);
    geom->setVertexArray(va.get());
#if OSG_VERSION_GREATER_THAN(3, 1, 8)
    if (ca.get()) geom->setColorArray(ca.get(), osg::Array::BIND_PER_VERTEX);
    if (na.get()) geom->setNormalArray(na.get(), osg::Array::BIND_PER_VERTEX);
#else
    if (ca.get()) { geom->setColorArray(ca.get()); geom->setColorBinding(osg::Geometry::BIND_PER_VERTEX); }
    if (na.get()) { geom->setNormalArray(na.get()); geom->setNormalBinding(osg::Geometry::BIND_PER_VERTEX); }
#endif
    geom->addPrimitiveSet(new osg::DrawArrays(GL_POINTS, 0, numPoints));
    
    osg::ref_ptr<osg::Geode> geode = new osg::Geode;
    geode->addDrawable(geom.get());
    
    //osg::ref_ptr<osg::MatrixTransform> mt = new osg::MatrixTransform;
    //mt->setMatrix(osg::Matrix::scale(scale) * osg::Matrix::translate(offset));
    //mt->addChild(geode.get());
    //return mt.release();
    return geode.release();
}

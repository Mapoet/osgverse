#pragma once

#if defined(osgdb_verse_ept_EXPORTS)
#  define osgdb_verse_eptset_EXPORTS __declspec(dllexport)
#else
#  define osgdb_verse_eptset_EXPORTS __declspec(dllimport)
#endif

#include <string>

namespace osg
{
	class Node;
}

namespace UFReadEpt
{
    enum PagedLodRangeMode
    {
        DISTANCE_FROM_EYE_POINT,
        PIXEL_SIZE_ON_SCREEN
    };
    
    //初始化点云读取设置（可以不调用，或者只调用一次）
    osgdb_verse_eptset_EXPORTS void initUFReadEpt( const double &g_MinimumExpiryTime = 0.0, //pagedlod过期时间
                                                const bool& isAddOffset = false, //读取点云时，点坐标是否加上偏移量
                                                const PagedLodRangeMode &RangeMode = PIXEL_SIZE_ON_SCREEN, //pagedlod范围模式
                                                const std::map<int, float> &evelToLodRangeMin = { {0, 5.0f}, //PagedLod的不同层级显示范围
                                                                                                     {1, 114.87f},
                                                                                                     {2, 124.573f},
                                                                                                     {3, 131.951f},
                                                                                                     {4, 137.973f},
                                                                                                     {5, 143.097f},
                                                                                                     {6, 147.577f},
                                                                                                     {7, 151.572f},
                                                                                                     {8, 155.185f},
                                                                                                     {9, 158.489f},
                                                                                                     {10, 161.539f},
                                                                                                     {11, 164.375f},
                                                                                                     {12, 167.028f},
                                                                                                     {13, 169.522f},
                                                                                                     {14, 171.877f} },
                                                const std::map<int, float> &levelToLodRangeMax = { {0, 250.0f}, //PagedLod的不同层级显示范围
                                                                                                     {1, 217.638f},
                                                                                                     {2, 200.685f},
                                                                                                     {3, 189.465f},
                                                                                                     {4, 181.195f},
                                                                                                     {5, 174.707f},
                                                                                                     {6, 169.403f},
                                                                                                     {7, 164.938f},
                                                                                                     {8, 161.099f},
                                                                                                     {9, 157.739f},
                                                                                                     {10, 154.761f},
                                                                                                     {11, 152.091f},
                                                                                                     {12, 149.676f},
                                                                                                     {13, 147.474f},
                                                                                                     {14, 145.453f} });
}

//读取UnityPoint点云
osgdb_verse_eptset_EXPORTS osg::Node* readNodeFromUnityPoint(const std::string& file, float invR = 1.0f);

//读取laz点云
osgdb_verse_eptset_EXPORTS osg::Node* readNodeFromLaz(const std::string& file, float invR = 1.0 / 65535.0f);

//读取Entwine点云文件（fileDir）为ept文件夹路径，不要传入ept.json的路径
#define readEntwineNodeFile(fileDir) osgDB::readNodeFile(std::string(fileDir) + ".verse_ept")

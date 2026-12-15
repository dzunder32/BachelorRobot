 #include "widget3d.h"

Widget3D::Widget3D(QWidget *parent) : QWidget(parent)
{
    _rootEntity = new Qt3DCore::QEntity();
    _view  = new Qt3DExtras::Qt3DWindow();
    _view->setRootEntity(_rootEntity);
    _widget3D = QWidget::createWindowContainer(_view);
    _widget3D->setMinimumSize(QSize(200, 100));
    _widget3D->setMaximumSize(_view->screen()->size());
    _view->defaultFrameGraph()->setClearColor(QColor(50,50,50));
    // Kamera
    _cameraEntity = _view->camera();
    _cameraEntity->lens()->setPerspectiveProjection(50.0f, 16.0f/9.0f, 0.1f, 2000.0f);
    _cameraEntity->setPosition(QVector3D(-1500.0f, 1700.0f, 1500.0f));
    _cameraEntity->setUpVector(QVector3D(0, 0, 1));
    _cameraEntity->setViewCenter(QVector3D(0, 0, 0));
    _cameraEntity->setFarPlane(20000);

    //Licht
    Qt3DCore::QEntity *lightEntity = new Qt3DCore::QEntity(_cameraEntity);
    Qt3DRender::QPointLight *light = new Qt3DRender::QPointLight(lightEntity);
    light->setColor("white");
    light->setIntensity(0.8);
    lightEntity->addComponent(light);
    Qt3DCore::QTransform *lightTransform = new Qt3DCore::QTransform(lightEntity);
    lightTransform->setTranslation(_cameraEntity->position());
    lightEntity->addComponent(lightTransform);

    //Auswahl der Kamera

    _camController = new CameraController(_rootEntity);

    //Andere Kameras
    //_camController = new Qt3DExtras::QOrbitCameraController(_rootEntity);
    //_camController = new Qt3DExtras::QFirstPersonCameraController(_rootEntity);

    _camController->setLinearSpeed( -1000.0f );
    _camController->setLookSpeed( -2000.0f );
    _camController->setCamera(_cameraEntity);

    trans_tool        = new Qt3DCore::QTransform();
    trans_polaris     = new Qt3DCore::QTransform();
    trans_calibrator  = new Qt3DCore::QTransform();
    trans_ref         = new Qt3DCore::QTransform();
    trans_point       = new Qt3DCore::QTransform();

    //LivePlot tracking------------------------------------------------------------------------------
    if (true)
    {
        livePlot = new LivePlot();

        connect(this, &Widget3D::updatePlt,
                livePlot, &LivePlot::addPts);

        connect(this, &Widget3D::updateRawData,
                livePlot, &LivePlot::addRawData);

        livePlot->show();

        setDecimalPlaces(4);

        // Polaris-Simulation

        QTimer *timer = new QTimer(this);

        connect(timer, &QTimer::timeout, this, [this]()
                {
                    static std::random_device rd;
                    static std::mt19937 gen(rd());

                    // Mittelwert und Standardabweichung
                    constexpr double muX = 100.0;
                    constexpr double sigmaX = 0.5;

                    constexpr double muY = 200.0;
                    constexpr double sigmaY = 1.0;

                    constexpr double muZ = 300.0;
                    constexpr double sigmaZ = 2.0;

                    std::normal_distribution<double> distX(muX, sigmaX);
                    std::normal_distribution<double> distY(muY, sigmaY);
                    std::normal_distribution<double> distZ(muZ, sigmaZ);

                    double x = distX(gen);
                    double y = distY(gen);
                    double z = distZ(gen);

                    // Quaternion-Rauschen
                    std::normal_distribution<double> quatNoise(0.0, 0.005);

                    double q0 = 1.0;
                    double qx = quatNoise(gen);
                    double qy = quatNoise(gen);
                    double qz = quatNoise(gen);

                    QQuaternion q(q0, qx, qy, qz);
                    q.normalize();

                    emit updateRawData({
                        x, y, z,
                        q.scalar(), q.x(), q.y(), q.z(),
                        0.001
                    });

                    emit updatePlt({x, y, z});
                });

        timer->start(2);
    //-------------------------------------------------------------------------------------------------
    }

    ToolVals=QVector <QVector <double>>(meanVal,QVector <double>(7,0));
    PolarisVals=ToolVals;
    CalibratorVals=ToolVals;



}
Widget3D::~Widget3D(){}

void Widget3D::addObject(Qt3DCore::QEntity *entity,QVector3D pos,QQuaternion quad)
{
    entity->Qt3DCore::QEntity::setParent(static_cast<Qt3DCore::QEntity*>(_rootEntity));
    auto *trans = new Qt3DCore::QTransform();
    entity->addComponent(trans);
    trans->setTranslation(pos);
    trans->setRotation(quad);
}

void Widget3D::addObject(Qt3DCore::QEntity *entity)
{
    entity->Qt3DCore::QEntity::setParent(static_cast<Qt3DCore::QEntity*>(_rootEntity));
}

QWidget *Widget3D::getQWidget() const
{
    return _widget3D;
}

void Widget3D::setDecimalPlaces(int val)
{
    decimalPlaces = val;
    livePlot->setDecimalPlaces(val);
}

void Widget3D::addTransTool(Qt3DCore::QEntity *entity)
{
    entity->addComponent(trans_tool);

}

void Widget3D::addPlane(Plane *plane)
{
   _plane = plane;
}

void Widget3D::addTransPolaris(Qt3DCore::QEntity *entity)
{
    entity->addComponent(trans_polaris);
    trans_polaris->setTranslation(QVector3D(2300,3200,1000));
    // trans_polaris->setRotationY(90);
    trans_polaris->setRotation(QQuaternion::fromEulerAngles(QVector3D(-20,90,0)));
    // trans_polaris->setRotation(QQuaternion::fromAxisAndAngle(QVector3D(0,1,0),90));
    // trans_polaris->setRotationX(-10);

}

void Widget3D::addTransCalibrator(Qt3DCore::QEntity *entity)
{
    entity->addComponent(trans_calibrator);
    trans_calibrator->setTranslation(QVector3D(980,700,712));
    float dotProduct =QVector3D::dotProduct(trans_calibrator->matrix().column(0).toVector3D(),trans_ref->matrix().column(0).toVector3D());
    float CaliRef_angle =qRadiansToDegrees(qAcos(dotProduct));
    qDebug()<<"CaliRef_angle"<<CaliRef_angle;
    sendAngle(CaliRef_angle);
}

void Widget3D::setRefMatrix(Qt3DCore::QTransform *ref)
{
    trans_ref = ref;
}


void Widget3D::getToolData(QVector<double> data)
{
    if (livePlot && data.size() == 8)
    {
        livePlot->addRawData({
            data[4],  // X
            data[5],  // Y
            data[6],  // Z
            data[0],  // Q0
            data[1],  // Qx
            data[2],  // Qy
            data[3],  // Qz
            data[7]   // Error
        });

        // Histogramme aktualisieren
        emit updatePlt({
            data[1],
            data[2],
            data[3]
        });
    }

    ToolMatrix = DataMatrix(ToolVals, data);

    if (_plane)
        _plane->setToolMatrix(
            trans_polaris->matrix() * ToolMatrix
            );
}

void Widget3D::getPolarisData(QVector <double> data)
{

    PolarisMatrix = DataMatrix(PolarisVals,data);
    trans_polaris->setMatrix(trans_ref->matrix()*PolarisMatrix.inverted());
}

void Widget3D::getCalibratorData(QVector <double> data)
{
    CalibratorMatrix = DataMatrix(CalibratorVals,data);
    trans_calibrator->setMatrix(trans_polaris->matrix()*CalibratorMatrix);
    float dotProduct =QVector3D::dotProduct(trans_calibrator->matrix().column(0).toVector3D(),trans_ref->matrix().column(0).toVector3D());
    float CaliRef_angle =qRadiansToDegrees(qAcos(dotProduct));
}


QVector <double> Widget3D::meanVector(QVector <QVector <double>> &vec,QVector <double> data)
{
    int ind;
    QVector <double> mVec(data.size(),0);
    vec.prepend(data);
    vec.removeLast();

    for (auto i:vec)
    {
        ind=0;
        for (auto j:i)
        {
            mVec[ind] = mVec[ind]+j;
            ind++;
        }
    }
    for (auto &i:mVec)
    {
        i = i/vec.size();
    }
    return mVec;
}
QMatrix4x4 Widget3D::DataMatrix(QVector <QVector <double>> &vals,QVector <double> data)
{
    QMatrix4x4 mat;
    QVector <double> meanData;
    meanData = meanVector(vals,data);
//    mat.rotate(QQuaternion::fromEulerAngles())
    mat.rotate(QQuaternion(meanData[0],meanData[1],meanData[2],meanData[3]));
    mat.setColumn(3,QVector4D(meanData[4],meanData[5],meanData[6],1));
    return mat;
}

double Widget3D::roundDecimalPlaces(double val)
{
    double multi = qPow(10,decimalPlaces);
    return qRound(val*multi)/multi;
}

void Widget3D::setFileName(QString name)
{
    livePlot->setConfigName(name);
    // livePlot2->setConfigName(name);
}

void Widget3D::setViewCenter(QVector3D point)
{
    _cameraEntity->setViewCenter(point);
}

void Widget3D::drawPoint(QVector3D position)
{
    // Create a new entity
    float size = 2;
    QColor color = QColor(0,0,0);
    Qt3DCore::QEntity *entity = new Qt3DCore::QEntity(_rootEntity);
    pointEntities.append(entity);
    // Create a sphere mesh and set its radius
    Qt3DExtras::QSphereMesh *sphere = new Qt3DExtras::QSphereMesh();
    sphere->setRadius(size);
    entity->addComponent(sphere);

    // Create a material and set its diffuse color
    Qt3DExtras::QPhongMaterial *material = new Qt3DExtras::QPhongMaterial();
    material->setDiffuse(color);
    entity->addComponent(material);

    // Create a transform and set its translation
    Qt3DCore::QTransform *transform = new Qt3DCore::QTransform();
    transform->setTranslation(position);
    entity->addComponent(transform);

}



void Widget3D::addCylinderBetweenPoints(const QVector3D& startPoint, const QVector3D& endPoint)
{
    Qt3DCore::QEntity *cylinderEntity = new Qt3DCore::QEntity(_rootEntity);
    lineEntities.append(cylinderEntity);
    // Create the cylinder mesh
    auto cylinder = new Qt3DExtras::QCylinderMesh(cylinderEntity);

    cylinder->setLength(endPoint.distanceToPoint(startPoint)); // Set the length based on the distance between the points
    cylinder->setRadius(1.5f); // Set the radius of the cylinder

    // Calculate the midpoint and rotation angles
    auto midPoint = (startPoint + endPoint) / 2;
    auto transPoint = endPoint - startPoint;
    // auto xAngle = atan(sqrt(pow(transPoint.z(), 2) + pow(transPoint.x(), 2)) / transPoint.y()) / M_PI * 180;
    auto xAngle = atan2(sqrt(pow(transPoint.z(), 2) + pow(transPoint.x(), 2)) , transPoint.y()) / M_PI * 180;

    // auto yAngle = (transPoint.x() == 0 && transPoint.z() == 0)? 0 : atan(transPoint.x() / transPoint.z()) / M_PI * 180;
    auto yAngle = (transPoint.x() == 0 && transPoint.z() == 0)? 0 : atan2(transPoint.x(), transPoint.z()) / M_PI * 180;

    // Create and configure the transformation node
    auto transform = new Qt3DCore::QTransform(cylinderEntity);
    transform->setRotationX(xAngle);
    transform->setRotationY(yAngle);
    transform->setTranslation(midPoint);

    // Add material to the cylinder
    auto material = new Qt3DExtras::QPhongMaterial(cylinderEntity);
    // material->setDiffuse("#ffff00");
    material->setDiffuse(QColor(100,0,0));// Set the color of the cylinder

    // Add components to the entity
    cylinderEntity->addComponent(cylinder);
    cylinderEntity->addComponent(transform);
    cylinderEntity->addComponent(material);
}


void Widget3D::deleteAllPoints()
{
    for (Qt3DCore::QEntity* entity : pointEntities) {
        delete entity;
    }
    pointEntities.clear();

}
void Widget3D::deleteAllLines()
{
//    qDebug()<<"Here!";
    for (Qt3DCore::QEntity* entity : lineEntities) {
        delete entity;
    }
    lineEntities.clear();
//    qDebug()<<"its aight!";
}


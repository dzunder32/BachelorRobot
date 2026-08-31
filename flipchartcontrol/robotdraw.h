#ifndef ROBOTDRAW_H
#define ROBOTDRAW_H

#include <QObject>
#include "kinematik.h"
#include <widget3d.h>
#include <plane.h>
#include "robot.h"
#include "letters.h"
#include <QVariant>
#include <QtMath>
#include <QMatrix4x4>
#include <QVector4D>

#define POINT    1
#define LINE     2
#define CIRCLE   3
#define POINT_UP 4

class RobotDraw : public QObject
{
      Q_OBJECT
public:
    RobotDraw(Kinematik *robotKinematik,Robot *robot, QVector3D sled_pos,Plane* plane, Widget3D *widget3d);
    ~RobotDraw();
    QTimer *_timer = new QTimer(this);


    bool dontDrawPoint    = false;
    bool lastPoint_drawn  = false;
    int prev_timerTime;
    int toolTipDistance = 0;
    double robotRange = 1000;
    float startX=0,startY=0,startZ=0;


    // void robDraw_onTimeout();
    void constructLetters (QString letter_Str);
    void resetShiftVector ();
    void initLetterSize   (float sizeFactor);
    void UpdatePlanePosition();
    bool queuePenDown;
    void setToolDist(float arg);
    void setXRotPt(float arg);
    QVector3D Plane2BasePoint (QVector3D point3D){return QVector3D(_plane->matrix() * point3D);}

    void setYRot(float arg);
    void enqueueLine(const QVector3D &start, const QVector3D &end);
    void enqueueCircle(const QVariantList& circleData);
    void enqueuePoint(QVector3D point);
    void buildTestQueue();


    void clearQueue();
private:
    Letters   *_letters;
    Widget3D  *_widget3d;
    Kinematik *_robotKinematik;
    Robot     *_robot;
    Plane     *_plane;

    bool  drawCircle       = false;
    bool start_2x = true;
    int circlePoints_counter;

    float angleStep        = 10;
    float xBoxSize,yBoxSize,xSpace,ySpace;
    float circlePoints_number;
    float prev_argX=0,prev_argY=0;


    double prev_l1=0,diff_l1=0;
    double a,b,c,l1;

    // --- Flags ---
    bool _sequenceRunning = false;
    bool _simulationMode = false;       // Simulation default

    int _timerTime = 200;              // Simulationsverzögerung

    QVector2D shiftVector;
    QVector3D robotPosition;
    QVector3D _l1BasePos;

    QMatrix4x4 robotMat, planeRobot_T;

    QVector <QVariantList> currentLetter;

    QVector3D Base2RobotPoint (QVector3D point3D){return QVector3D(robotMat.inverted() * point3D);}
    QVector3D Base2PlanePoint (QVector3D point3D){return QVector3D(_plane->matrix().inverted() * point3D);}
    QVector3D Plane2RobotPoint(QVector3D point3D){return QVector3D((robotMat.inverted() * _plane->matrix()) * point3D);}
    QVector3D Robot2BasePoint (QVector3D point3D){return QVector3D(robotMat * point3D);}

    double cartDistance(QVector3D V1,QVector3D V2){QVector3D V_diff=V2-V1;return V_diff.length();}
    bool shiftVec_inPlane();


    void addLetter2Buffer();
    void getLetterData(QChar char_letter);
    void gotoNextBox();

    void robot_moveCircular(QVector<QVector2D> circlePoints);
    void speedUpRobot(){_robot->speedUp();}
    void slowDownRobot(){_robot->slowDown();}


    void initCirclePointsSpeedUp(float range);
    void setL1(double val);
    float calculateAngleBetweenVectors(QVector3D vectorA, QVector3D vectorB);
    void  calculateL1_new(QVector3D adjustPoint);
    void  CirclePreview(QVariantList circleList,bool enqueue);
    void adjustRobotRangeHeigth(float height);

    enum class CommandType
    {
        PenUp,
        PenDown,
        MoveTo,
        DrawTo,
        Circle,
        Home
    };

    struct RobotCommand
    {
        CommandType type;

        QVector3D point;

        QVariantList circleData;

        bool fullCircle;        // optional für Kreise
    };

    QQueue<RobotCommand> commandQueue;

    void executeHome();
    void executePenDown(QVector3D point);
    void executePenUp(QVector3D point);
    void executeDraw(QVector3D point);
    void executeMove(QVector3D point);
    void commandFinished();
    void executeNext();
    void executeCircle(RobotCommand cmd);

    void simulateMovement(QVector3D planePoint);
    void simulateRobot();
    bool penDown;
    void enqueueLetter();
    QVector3D currentTrajectoryEnd;
    bool trajectoryStarted = false;
    bool movePointQueued=false;
    void enqueueMovePoint(QVector3D point);
public slots:
    void startSequence();      // Startet Sequenz (ohne Timer)
    void stopSequence();       // Stoppt Sequenz
    void setTimerTime(int ms){_timerTime=ms;}  // Simulationsgeschwindigkeit

    float getZDPx(){return _plane->xLimit/2-40;}
    void saveSettings();
    void loadSettings();

    void onRobotPositionReached();     // Roboter oder Simulation meldet "fertig"

signals:
//    void changeTimerSpeed(float factor);
    void drawLine(QVector3D start,QVector3D end);
    void drawPoint_Widget(QVector3D point);
    void robotRangeChanged(float);
    void clearGW();
    void robotConnectionStatus(bool);
};

#endif // ROBOTDRAW_H

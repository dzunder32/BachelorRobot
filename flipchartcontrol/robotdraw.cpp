
#include "robotdraw.h"

RobotDraw::RobotDraw(Kinematik *robotKinematik, Robot *robot, QVector3D sled_pos, Plane* plane, Widget3D *widget3d)
{
    _letters        = new Letters;
    _robot          = robot;
    _plane          = plane;
    _widget3d       = widget3d;
    _l1BasePos      = sled_pos;
    _robotKinematik = robotKinematik;
    _robotKinematik->setJoints(0,0,90,0,90,0,0);

    //Warten bei Verbindung mit echten Roboter
    QObject::connect(_robot,SIGNAL(positionReached()),this,SLOT(onRobotPositionReached()));

    setL1(0);
    robotMat.rotate(90,QVector3D(0,0,1));
    UpdatePlanePosition();
    initLetterSize(0.5);
    _sequenceRunning=false;
    commandQueue.clear();
}

RobotDraw::~RobotDraw()
{
    saveSettings();
}

void RobotDraw::buildTestQueue()
{
    commandQueue.clear();

    float shifty=100;
    enqueueLine(
        QVector3D(-150, 0-shifty, 0),
        QVector3D(150, 0-shifty, 0));

    QVariantList circle;
    circle << 150.0f;
    circle << QVector2D(0,0-shifty);
    circle << QVector2D(0,360);

    enqueueCircle(circle);

    commandQueue.enqueue({
        CommandType::PenUp,
        currentTrajectoryEnd
    });

    enqueueMovePoint(QVector3D(-50,100,50));

    commandQueue.removeLast();
//    commandQueue.removeFirst();

    initLetterSize(1);
    shiftVector = QVector2D(-180,170-shifty);
    constructLetters("HELLO");

    commandQueue.enqueue({
        CommandType::PenUp,
        currentTrajectoryEnd
    });

    enqueueMovePoint(QVector3D(0,0,50));
    commandQueue.removeLast();

    shiftVector = QVector2D(-180,-280-shifty);
    constructLetters("WORLD");


    qDebug() << "Queue Size =" << commandQueue.size();
}


void RobotDraw::startSequence()
{
    if(_sequenceRunning)
        return;

    _sequenceRunning = true;

    // Neue Zeichnung beginnt
    trajectoryStarted = false;
    currentTrajectoryEnd = QVector3D();

    start_2x = true;

    _robot->slowDown();
    executeNext();
}
void RobotDraw::stopSequence()
{
    // commandQueue.clear();

    trajectoryStarted = false;
    // currentTrajectoryEnd = QVector3D();

    // penDown = false;

    _sequenceRunning = false;
    // qDebug() << "=== NEW TRAJECTORY READY ===";
}


void RobotDraw::commandFinished()
{
    qDebug() << "COMMAND FINISHED";

    executeNext();
}

void RobotDraw::executeNext()
{

    qDebug() << "========== executeNext ==========";
    qDebug() << "queue size:" << commandQueue.size();

    emit robotConnectionStatus(_robot->IsConnected());

    if(!_sequenceRunning)
        return;
    here:
    if(commandQueue.isEmpty())
    {
        qDebug() << "Queue finished";
        if(start_2x)
        {
            qDebug()<<"start2x";
            commandQueue.enqueue({
                CommandType::PenUp,
                 currentTrajectoryEnd
            });
            commandQueue.enqueue({
                CommandType::Home
            });
            start_2x=false;
            goto here;
        }
        stopSequence();
        _sequenceRunning = false;
        return;
    }

    RobotCommand cmd = commandQueue.dequeue();

    switch(cmd.type)
    {
    case CommandType::PenUp:
        executePenUp(cmd.point);
        break;

    case CommandType::PenDown:
        executePenDown(cmd.point);
        break;

    case CommandType::MoveTo:
        executeMove(cmd.point);
        break;

    case CommandType::DrawTo:
        executeDraw(cmd.point);
        break;

    case CommandType::Circle:
        executeCircle(cmd);
        break;

    case CommandType::Home:
        executeHome();
        break;
    }
}

void RobotDraw::executeMove(QVector3D planePoint)
{
    qDebug() << "MOVE TO" << planePoint;

    simulateMovement(planePoint);

    if(_robot->IsConnected()||_simulationMode)
    {
        _robot->UpdatePosition();
    }
    else
    {
        simulateRobot();
    }
}

void RobotDraw::simulateRobot()
{
    QTimer::singleShot(
        _timerTime,
        this,
        &RobotDraw::commandFinished
        );
}

void RobotDraw::simulateMovement(QVector3D planePoint)
{
    calculateL1_new(Plane2BasePoint(planePoint));
    QVector3D robotPoint = Plane2RobotPoint(planePoint);
    // robotPoint+=QVector3D(diff_l1,0,0);


    _robotKinematik->RobotPosition::setPoint(robotPoint.x(),
                                             robotPoint.y(),
                                             robotPoint.z(),
                                             a,b,c,l1);
    _robotKinematik->invers();

    _robotKinematik->ToolMovement(Transformations::C,-_robotKinematik->j6());

}

void RobotDraw::executeDraw(QVector3D point)
{
    qDebug() << "DRAW TO" << point;

    simulateMovement(point);
    qDebug()<<"robotPoint"<<point;
    if(penDown){
        emit drawLine(Plane2BasePoint(currentTrajectoryEnd),Plane2BasePoint(point));
        qDebug()<<"drawLine"<<currentTrajectoryEnd<<point;
    }

    currentTrajectoryEnd = point;
    if(_robot->IsConnected()||_simulationMode)
    {
        _robot->slowDown();
        _robot->UpdatePositionLinear();
    }
    else
    {
        simulateRobot();
    }

}

void RobotDraw::executePenUp(QVector3D point)
{
    qDebug() << "PEN UP";
    point+=QVector3D(0,0,50);
    // point.setZ(50);
    simulateMovement(point);
    _robot->slowDown();
    penDown = false;
    if(_robot->IsConnected()||_simulationMode)
    {
        _robot->UpdatePositionLinear();
    }
    else
    {
        simulateRobot();
    }
}

void RobotDraw::executePenDown(QVector3D point)
{
    qDebug() << "PEN DOWN"<< point;
    _robot->speedUp();
    simulateMovement(point);
    penDown = true;
    currentTrajectoryEnd = point;

    if(_robot->IsConnected()||_simulationMode)
    {
        _robot->UpdatePositionLinear();
    }
    else
    {
        simulateRobot();
    }
}

void RobotDraw::executeHome()
{
    qDebug() << "HOME";

    _robotKinematik->setJoints(0,0,90,0,90,0,0);
    _robotKinematik->invers();

    if(_robot->IsConnected()||_simulationMode)
    {
        _robot->UpdatePosition();
    }
    else
    {
        simulateRobot();
    }
}

void RobotDraw::executeCircle(RobotCommand cmd)
{
    QVariantList currCircle = cmd.circleData;
    QVector <QVector2D> robotCirclePts_vec;
    float radius = currCircle[0].toFloat();
    QVector2D center = currCircle[1].value<QVector2D>();
    QVector2D angleLimits = currCircle[2].value<QVector2D>();
    float start_angle  = angleLimits[0];
    float end_angle   = angleLimits[1];
    float angle_range = abs(end_angle - start_angle);
    float mid_angle;
    if(start_angle < end_angle)
    {mid_angle = angle_range/2 + start_angle;}
    else
    {mid_angle = angle_range/2 + end_angle;}

    QVector2D end_circlePt, mid_circlePt, start_circlePt;
    start_circlePt.setX(center.x() + (radius * qCos(qDegreesToRadians(start_angle))));
    start_circlePt.setY(center.y() + (radius * qSin(qDegreesToRadians(start_angle))));
    robotCirclePts_vec.append(start_circlePt);

    if(angle_range==360){end_angle = mid_angle; mid_angle = angle_range/4 + start_angle; drawCircle = true;}

    mid_circlePt.setX(center.x() + (radius * qCos(qDegreesToRadians(mid_angle))));
    mid_circlePt.setY(center.y() + (radius * qSin(qDegreesToRadians(mid_angle))));
    robotCirclePts_vec.append(mid_circlePt);

    end_circlePt.setX(center.x() + (radius * qCos(qDegreesToRadians(end_angle))));
    end_circlePt.setY(center.y() + (radius * qSin(qDegreesToRadians(end_angle))));

    robotCirclePts_vec.append(end_circlePt);

//    currentTrajectoryEnd = start_circlePt.toVector3D();
    currentTrajectoryEnd = end_circlePt.toVector3D();
    initCirclePointsSpeedUp(angle_range);

    calculateL1_new(Plane2BasePoint(center.toVector3D()));

    QVector <QVector <double>> J_Vec;

    for(QVector2D point: robotCirclePts_vec)
    {
        QVector3D pointRobot = Plane2RobotPoint(point.toVector3D() );
        _robotKinematik->RobotPosition::setPoint(pointRobot.x(),
                                                 pointRobot.y(),
                                                 pointRobot.z(),
                                                 a,b,c,l1     );
        _robotKinematik->invers();
        J_Vec.append({_robotKinematik->j1(),_robotKinematik->j2(),_robotKinematik->j3(),_robotKinematik->j4(),_robotKinematik->j5(),0,_robotKinematik->j7()});
    }

    if(_robot->IsConnected()||_simulationMode)
    {
        _robot->MoveCircularJ(J_Vec[0], J_Vec[1], J_Vec[2], l1, cmd.fullCircle);
        CirclePreview(currCircle,false);

    }
    else
    {
        // CirclePreview(currCircle,true);
        simulateRobot();
    }
}

void RobotDraw::enqueueLine(
    const QVector3D& start,
    const QVector3D& end)
{
    if(!trajectoryStarted)
    {
        commandQueue.enqueue({
            CommandType::MoveTo,
            start + QVector3D(0,0,50)
        });

        commandQueue.enqueue({
            CommandType::PenDown,
            start
        });

        trajectoryStarted = true;
    }
    else if((start - currentTrajectoryEnd).length() > 1.0)
    {
        if(!movePointQueued)
        {
            commandQueue.enqueue({
                CommandType::PenUp,
                currentTrajectoryEnd
            });
        }

        commandQueue.enqueue({
            CommandType::MoveTo,
            start + QVector3D(0,0,50)
        });

        commandQueue.enqueue({
            CommandType::PenDown,
            start
        });

        movePointQueued = false;
    }

    commandQueue.enqueue({
        CommandType::DrawTo,
        end
    });

    currentTrajectoryEnd = end;

    drawLine(Plane2BasePoint(start),Plane2BasePoint(end));
}


void RobotDraw::enqueueMovePoint(QVector3D point)
{
    commandQueue.enqueue({
        CommandType::MoveTo,
        point
    });

    trajectoryStarted = true;
    currentTrajectoryEnd = point;
}

void RobotDraw::enqueuePoint(QVector3D point)
{
    commandQueue.enqueue({
        CommandType::MoveTo,
        point + QVector3D(0,0,50)
    });

    commandQueue.enqueue({
        CommandType::PenDown,
        point
    });

    commandQueue.enqueue({
        CommandType::PenUp,
        point
    });

    trajectoryStarted = true;
    currentTrajectoryEnd = point;
    drawPoint_Widget(Plane2BasePoint(point));
}


void RobotDraw::enqueueCircle(const QVariantList& circleData)
{
    float radius =
        circleData[0].toFloat();

    QVector2D center =
        circleData[1].value<QVector2D>();

    QVector2D angleLimits =
        circleData[2].value<QVector2D>();

    float startAngle = angleLimits.x();
    float endAngle   = angleLimits.y();

    QVector3D startCirclePoint(
        center.x() +
            radius * qCos(qDegreesToRadians(startAngle)),
        center.y() +
            radius * qSin(qDegreesToRadians(startAngle)),
        0);

    QVector3D endCirclePoint(
        center.x() +
            radius * qCos(qDegreesToRadians(endAngle)),
        center.y() +
            radius * qSin(qDegreesToRadians(endAngle)),
        0);

    if(!trajectoryStarted)
    {
        commandQueue.enqueue({
            CommandType::MoveTo,
            startCirclePoint + QVector3D(0,0,50)
        });

        commandQueue.enqueue({
            CommandType::PenDown,
            startCirclePoint
        });

        trajectoryStarted = true;
    }
    else if((startCirclePoint - currentTrajectoryEnd).length() > 1.0)
    {
        commandQueue.enqueue({
            CommandType::PenUp,
            currentTrajectoryEnd
        });

        commandQueue.enqueue({
            CommandType::MoveTo,
            startCirclePoint + QVector3D(0,0,50)
        });

        commandQueue.enqueue({
            CommandType::PenDown,
            startCirclePoint
        });
    }

    RobotCommand cmd;

    cmd.type = CommandType::Circle;
    cmd.circleData = circleData;

    float angleRange =
        qAbs(endAngle - startAngle);

    cmd.fullCircle = (angleRange >= 359.0f);

    commandQueue.enqueue(cmd);
    if(cmd.fullCircle)
    {
        currentTrajectoryEnd = startCirclePoint;
    }
    else
    {
        currentTrajectoryEnd = endCirclePoint;
    }
    if(!_robot->IsConnected())
    {   CirclePreview(circleData,true);}
    else{
        CirclePreview(circleData,false);
    }
}



void RobotDraw::enqueueLetter()
{
    for(const QVariantList& list : currentLetter)
    {
        int type = list[0].toInt();

        if(type == LINE)
        {
            QVector3D start =
                list[1].value<QVector2D>().toVector3D();

            QVector3D end =
                list[2].value<QVector2D>().toVector3D();

            enqueueLine(start,end);
        }

        if(type == CIRCLE)
        {
            QVariantList circleData;

            circleData << list[1];
            circleData << list[2];
            circleData << list[3];

            enqueueCircle(circleData);
        }
    }
}

void RobotDraw::onRobotPositionReached()
{
    qDebug()<<"Reached!";
    commandFinished();
}



void RobotDraw::UpdatePlanePosition()
{

    QMatrix4x4 curr_planeRobot_T =  robotMat.inverted() * _plane->matrix();
    QMatrix4x4 subtract_T = planeRobot_T - curr_planeRobot_T;
    float sum_T = 0;

    for (int i=0;i<4;i++){
        for (int k=0;k<4;k++){
            sum_T += abs(subtract_T(i,k));
        }
    }

    if(sum_T>1)
    {
        planeRobot_T = curr_planeRobot_T;
        QQuaternion rotMatrix=QQuaternion::fromAxisAndAngle(QVector3D(0,1,0),180) * QQuaternion::fromAxisAndAngle(QVector3D(1,0,0),-10);
        QVector3D ew = CalculateEw(planeRobot_T * QMatrix4x4(rotMatrix.toRotationMatrix()));
        a=ew.x();
        b=ew.y();
        c=ew.z();
        calculateL1_new(_plane->translation());
    }else{}
    sum_T=0;
}



float RobotDraw::calculateAngleBetweenVectors(QVector3D vectorA, QVector3D vectorB) {
    float dotProduct = QVector3D::dotProduct(vectorA, vectorB);
    float magnitudeA = vectorA.length();
    float magnitudeB = vectorB.length();

    float angleInRadians = acos(dotProduct / (magnitudeA * magnitudeB));
    return angleInRadians * (180.0 / M_PI); // Convert radians to degrees
}

//adjust the distance between the Robotbase and
void RobotDraw::adjustRobotRangeHeigth(float height)
{
    float max_range   = 1350;
    float min_range   = 900;
    float max_height  = 1000;
    float min_height  = 0;
    float diff_height = max_height-min_height;
    float diff_range  = max_range-min_range;

    float curr_height = height - min_height;

    if(height<max_height){
        float height_percent = diff_height / curr_height;
        float curr_range = (diff_range/height_percent)+min_range;
        robotRange = curr_range;
    }else{
        qDebug()<<"point to high";
        robotRange = max_range;

    }
   emit robotRangeChanged(robotRange);

}

//L1 Adjustments to cover more space in the Plane
void RobotDraw::calculateL1_new(QVector3D adjustPoint)
{
    QVector3D line_position_3d   = _l1BasePos;
    QVector3D plane_position_3d  = adjustPoint;
    QVector3D vec_subtraction_3d = line_position_3d - plane_position_3d;
    QVector3D line_direction_3d  = robotMat.column(0).toVector3D();
    QVector3D axisLift_3d        = QVector3D(0,0,277);
    adjustRobotRangeHeigth(Base2RobotPoint(adjustPoint).z());

    float     prefRob_range      = robotRange;
    float     maxRob_range       = 1400;
    QVector <QVector3D> solutionVec_3d;

    QVector3D center1_3d   = line_position_3d - (line_direction_3d*800) + axisLift_3d;
    QVector3D center2_3d   = line_position_3d + (line_direction_3d*800) + axisLift_3d;

    float     dotProduct   = QVector3D::dotProduct(vec_subtraction_3d, line_direction_3d);
    float     k            = -dotProduct/line_direction_3d.lengthSquared();
    QVector3D minDist_3d   = line_position_3d + k * line_direction_3d;
    QVector3D distPlane_3d = plane_position_3d - minDist_3d + axisLift_3d;

    QVector3D distPlaneSphere1_3d    = center1_3d - plane_position_3d;
    QVector3D distPlaneSphere2_3d    = center2_3d - plane_position_3d;

    QVector2D xzProjectionCenter_2d  = QVector2D(line_position_3d.x(), center1_3d.z());
    QVector2D xzProjectionPlane_2d   = QVector2D(plane_position_3d.x(),plane_position_3d.z());
    QVector2D xzProjection_dist_2d   = xzProjectionCenter_2d - xzProjectionPlane_2d;
//    qDebug()<<"line_position:"<<line_position_3d;
    float rectBorderY_min = line_position_3d.y() - 780;
    float rectBorderY_max = line_position_3d.y() + 780;
    float rectBorderZ_min = line_position_3d.z() - prefRob_range;
    float rectBorderZ_max = line_position_3d.z() + prefRob_range;

    bool rectCheckY = (plane_position_3d.y() >= rectBorderY_min)  && (plane_position_3d.y() <= rectBorderY_max);
    bool rectCheckZ = (plane_position_3d.z() >= rectBorderZ_min)  && (plane_position_3d.z() <= rectBorderZ_max);

    float angle1, angle2;
    bool multipleSolutions = false;

    if(distPlane_3d.length() < prefRob_range)
    {
        float alpha = acos(distPlane_3d.length()/prefRob_range);
//        qDebug()<<"alpha"<<alpha * (180.0/M_PI);

        QVector3D S1 = minDist_3d - ((prefRob_range*sin(alpha)) * line_direction_3d);
        QVector3D S2 = minDist_3d + ((prefRob_range*sin(alpha)) * line_direction_3d);

        //check wether Plane Position is in Rect
        //frontal check
        if(xzProjection_dist_2d.length()<maxRob_range){
            //side check
            if(rectCheckY && rectCheckZ){
//                qDebug()<<"plane in Rect!";
                solutionVec_3d.append(S1);
                solutionVec_3d.append(S2);
                QVector3D dist1 = S1 - plane_position_3d;
                QVector3D dist2 = S2 - plane_position_3d;

                angle1 = calculateAngleBetweenVectors(dist1,_plane->matrix().column(2).toVector3D());
                angle2 = calculateAngleBetweenVectors(dist2,_plane->matrix().column(2).toVector3D());
                multipleSolutions = true;
            }
            else{
                if(distPlaneSphere1_3d.length()<maxRob_range){
//                    qDebug()<<"in Sphere1";
                   solutionVec_3d.append(S2);
                }
                else if(distPlaneSphere2_3d.length()<maxRob_range){
//                    qDebug()<<"in Sphere2";
                    solutionVec_3d.append(S1);
                }
                else{qDebug()<<"plane not reachable!";}
            }
        }
        else{
//            qDebug()<<"plane not reachable, frontCheck not good";
        }
    }
    else{
//        qDebug()<<"min Distance 2 Plane!";
        solutionVec_3d.append(minDist_3d);
    }

    for(QVector3D &vec:solutionVec_3d){
//        qDebug()<<"solution:"<<vec;
        if(vec.y() > rectBorderY_max){
            vec.setY(line_position_3d.y()+780);
        }else if( vec.y() < rectBorderY_min){
            vec.setY(line_position_3d.y()-780);}
    }

    if(solutionVec_3d.isEmpty()){
        qDebug()<<"no solutions";return;}
    //when having 2 solutions for L1 -> check which one is behind the plane!
    if(multipleSolutions && angle1 > angle2)
        solutionVec_3d.removeFirst();

    QVector3D solution_3d = solutionVec_3d.first();

    float new_l1 = solution_3d.y() - line_position_3d.y();
    setL1(new_l1);
}


void RobotDraw::setL1(double val)
{
    // qDebug()<<"newL1:"<<val;
    diff_l1 = prev_l1 - val;
    l1=val;
    robotPosition = _l1BasePos + QVector3D(0,l1,0);
    robotMat.setColumn(3,QVector4D(robotPosition,1));
    prev_l1=l1;
}



void RobotDraw::CirclePreview(QVariantList circleList,bool enqueue)
{
    float     radius      = circleList[0].toFloat();
    QVector2D center      = circleList[1].value<QVector2D>();
    QVector2D angleLimits = circleList[2].value<QVector2D>();

    float    start_angle  = angleLimits[0];
    float    end_angle    = angleLimits[1];

    QVector2D prev_circlePt;
    prev_circlePt.setX(center.x() + (radius * qCos(qDegreesToRadians(start_angle))));
    prev_circlePt.setY(center.y() + (radius * qSin(qDegreesToRadians(start_angle))));

    // currentTrajectoryEnd = prev_circlePt;

    if(end_angle>start_angle)
    {
        for (float angle = start_angle; angle <= end_angle; angle += angleStep)
        {
            QVector2D circlePt;
            circlePt.setX(center.x() + (radius * qCos(qDegreesToRadians(angle))));
            circlePt.setY(center.y() + (radius * qSin(qDegreesToRadians(angle))));
            qDebug() << "prev" << prev_circlePt;
            qDebug() << "curr" << circlePt;
            if(enqueue){    /*commandQueue.enqueue({CommandType::DrawTo,prev_circlePt});*/
                            commandQueue.enqueue({CommandType::DrawTo,circlePt});
            }
            else{   }
            emit drawLine(Plane2BasePoint(circlePt),Plane2BasePoint(prev_circlePt));

            prev_circlePt = circlePt;
        }
    }else
    {
        for (float angle = start_angle; angle >= end_angle; angle -= angleStep)
        {
            QVector2D circlePt;
            circlePt.setX(center.x() + (radius * qCos(qDegreesToRadians(angle))));
            circlePt.setY(center.y() + (radius * qSin(qDegreesToRadians(angle))));

            if(enqueue){    /*commandQueue.enqueue({CommandType::DrawTo,prev_circlePt})*/;
                            commandQueue.enqueue({CommandType::DrawTo,circlePt});
            }
            else {  emit drawLine(Plane2BasePoint(circlePt),Plane2BasePoint(prev_circlePt));}
            emit drawLine(Plane2BasePoint(circlePt),Plane2BasePoint(prev_circlePt));

            prev_circlePt = circlePt;
        }
    }
}


void RobotDraw::initCirclePointsSpeedUp(float angle_range){
    circlePoints_number = qRound(angle_range/angleStep);
    circlePoints_counter = 0;
    // changeTimerSpeed(5);
}


void RobotDraw::initLetterSize(float sizeFactor)
{
    qDebug()<<"init"<<QThread::currentThreadId();
    _letters->changeLetterSize(sizeFactor);

    xSpace = _letters->LetterSizeX *0.6;
    ySpace = _letters->LetterSizeY *0.1;
    xBoxSize = _letters->LetterSizeX * 1.2;
    yBoxSize = _letters->LetterSizeY * 1.2;

    resetShiftVector();
}


void RobotDraw::constructLetters(QString letter_Str)
{
    for (int i =  0; i < letter_Str.length(); ++i)
    {
        if(!shiftVec_inPlane())
        {
            qDebug()<<"plane is Full!"<<shiftVector;
            qDebug()<<"whatString:"<<letter_Str.at(i);
            break;
        }
        else{
            getLetterData(letter_Str.at(i));
        }
    }
}


void RobotDraw::getLetterData(QChar char_letter)
{

    if(char_letter == ' ' && shiftVector.x() <_plane->xLimit/2 - xBoxSize)
    {
        gotoNextBox();
    }
    else if(char_letter == '\n')
    {
        shiftVector.setX(_plane->xLimit/2);
        gotoNextBox();
    }
    else
    {
        currentLetter = _letters->getLetterVec(char_letter);
        qDebug()<<"CURRlETTER"<<char_letter;

        if(currentLetter[0][0].value<int>()==-1)
        {
            qDebug()<<"no Letter found";
        }
        else
        {
            _letters->shiftLetter(currentLetter,shiftVector);
            enqueueLetter();
            gotoNextBox();
        }
    }
}

void RobotDraw::gotoNextBox()
{

   shiftVector+=QVector2D(xBoxSize,0);
    if(shiftVector.x()>_plane->xLimit/2-xBoxSize)
    {
        shiftVector.setX(-_plane->xLimit/2 + xSpace);
        shiftVector-=QVector2D(0,yBoxSize);
    }
}


void RobotDraw::resetShiftVector()
{
    shiftVector.setX(-_plane->xLimit/2 + xSpace);
    shiftVector.setY( _plane->yLimit/2 - yBoxSize + ySpace);
    qDebug()<<shiftVector;
}

void RobotDraw::clearQueue(){
    commandQueue.clear();
}



bool RobotDraw::shiftVec_inPlane()
{
    bool x_inPlane =  (shiftVector.x() >= -_plane->xLimit/2 + xSpace) && (shiftVector.x() <= _plane->xLimit/2-xBoxSize);
    bool y_inPlane =  (shiftVector.y() >= -_plane->yLimit/2) && (shiftVector.y()<=_plane->yLimit/2 - yBoxSize + ySpace + 1);
    return (y_inPlane);
}


void RobotDraw::setToolDist(float arg){
    float ToolDistPt_x = _plane->ToolDist_PtX;
    _plane->adjustToolOffset(arg);
    // robot_setPoint(Plane2RobotPoint(QVector3D(ToolDistPt_x,0,0)));
    QVector3D pt=QVector3D(ToolDistPt_x,0,0);
    startZ=arg;

}


void RobotDraw::setXRotPt(float arg){
    float dtRot=arg-prev_argX;
    float ToolDistPt_x = _plane->ToolDist_PtX;
    QVector3D planePt = QVector3D(0,0,dtRot);
    float alpha = qRadiansToDegrees(qAtan2(planePt.z(),ToolDistPt_x));
    QVector3D xRotPt  = Plane2RobotPoint(planePt);
    QVector3D dtBase=Plane2BasePoint(planePt)-_plane->translation();


    _plane->planeToolTransform->setRotationY(_plane->planeToolTransform->rotationY()-alpha);
//    _plane->setTranslation(_plane->translation()+dtBase);
//    _plane->setRotationX(_plane->rotationX()-alpha);

    enqueuePoint(QVector3D());
    prev_argX=arg;
    startX=arg;
}


void RobotDraw::setYRot(float arg){
    // _plane->setToolOffset(0,arg,0,ui->spinBox_xRot->value());

    float dtRot=arg-prev_argY;
    float ToolDistPt_x = _plane->ToolDist_PtX;
    QVector3D yRotPt = Plane2RobotPoint(QVector3D(ToolDistPt_x,-100,dtRot));
    float opposite1 = arg;
    float adjacent1 = 100;
    float alpha1 =  atan2(opposite1,adjacent1);
    _plane->planeToolTransform->setRotationX(qRadiansToDegrees(alpha1));
    _plane->setRotationY(90-qRadiansToDegrees(alpha1));
    qDebug()<<dtRot;

    enqueuePoint(QVector3D(ToolDistPt_x,-100,0));
    prev_argY=arg;

    startY=arg;

}


void RobotDraw::saveSettings()
{
    QSettings s("DenisFirma", "RobotDrawApp");

    // Tool Distanz
    s.setValue("tool/startZ", startZ);

    // X‑Rotation
    s.setValue("tool/startX",    startX);

    // Y‑Rotation
    s.setValue("tool/startY",    startY);

    // Plane Position
    s.setValue("plane/pos", _plane->translation());
    qDebug()<<"saved";
}


void RobotDraw::loadSettings()
{
    QSettings s("DenisFirma", "RobotDrawApp");

    // Tool Distanz
    startZ = s.value("tool/startZ", 0.0f).toFloat();
    setToolDist(startZ);

    // X‑Rotation
    startX    = s.value("tool/startX",    0.0f).toFloat();
    setXRotPt(startX);

    // Y‑Rotation
    startY    = s.value("tool/startY",    0.0f).toFloat();
    setYRot(startY);

    // Plane Position
    // QVector3D pos = s.value("plane/pos", _plane->translation();
    // _plane->setTranslation(pos);
    qDebug()<<"loaded";
    qDebug()<<startZ;
}


#ifndef FLOWEXAMINER_H
#define FLOWEXAMINER_H

#include <QDialog>
#include <memory>

namespace Ui {
    class FlowExaminer;
}
class Project_sV;
class FlowField_sV;

class FlowExaminer : public QDialog
{
    Q_OBJECT

public:
    explicit FlowExaminer(Project_sV *project, QWidget *parent = 0);
    ~FlowExaminer();

    void examine(int leftFrame);
	void loadFlow();
	
private:
    Ui::FlowExaminer *ui;

    Project_sV *m_project;
    std::shared_ptr<const FlowField_sV> m_flowLR;
    std::shared_ptr<const FlowField_sV> m_flowRL;

	// current frame
	int frame;
	// color flow amplification
	float m_boost;
private slots:
    void slotMouseMoved(float x, float y);
    void updateFlow();
    
public slots:
	void newAmplification(int val);
	
protected:
	void wheelEvent(QWheelEvent *);
    void keyPressEvent(QKeyEvent *event);
    
signals:
     void frameChanged();
};

#endif // FLOWEXAMINER_H

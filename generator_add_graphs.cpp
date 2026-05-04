// generator_add_graphs.cpp: определяет точку входа для приложения.
//

#include <qgridlayout.h>
#include <QApplication>
#include <QMainWindow>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QTimer>
#include <qvalueaxis.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <iostream>
#include <string>
#include <sstream>
#include <fstream>
#include <windows.h>
#include <rapidcsv.h>
#include <chrono>
#include <random>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <atomic>

#define PATTERNS_PATH "patterns.csv"
#define MODULES_NAMES_PATH "module_names.txt"
#define DEFAULT_POINT 3.5
#define DEFAULT_COUNT_OF_SENSORS 32

using namespace std::chrono;
std::vector<std::string> allID;
rapidcsv::Document doc(PATTERNS_PATH, rapidcsv::LabelParams(0, 0), rapidcsv::SeparatorParams(',', true, true));
std::random_device rd;   // non-deterministic generator
std::mt19937 gen(rd());  // to seed mersenne twister.

std::mutex data_mtx;

std::atomic<bool> running = true;//включенность потоков для неожиданного отключения программы
std::thread sensorsThread;//поток датчиков
std::thread moduleThread;//поток модуля
std::vector<double>* coeffs;//массив массивов точек
std::string* patternNames;//массив массивов точек


struct Module {
	std::string id;
	double sensors[DEFAULT_COUNT_OF_SENSORS][10];
	std::string sensorsPatternName[DEFAULT_COUNT_OF_SENSORS];
};

Module module;

Module getSnapshot() {
	std::lock_guard<std::mutex> lock(data_mtx);
	return module;//получение модуля 
}


int sensorIndex[DEFAULT_COUNT_OF_SENSORS] = {0};//индексы датчиков

void FillCoeffs() { // заполнение массива точек
	coeffs = new std::vector<double>[allID.size()];//выделение памяти по количеству паттернов
	patternNames = new std::string[allID.size()];
	std::string* coeffsLines = new std::string[allID.size()]; //массив линий точек
	for (int i = 0; i < allID.size(); i++) {
		coeffsLines[i] = doc.GetCell<std::string>("coeffs", allID[i]);//получение ячейки из колонки coeffs по названию паттерна
		coeffsLines[i].erase(std::remove(coeffsLines[i].begin(), coeffsLines[i].end(), '['), coeffsLines[i].end());
		coeffsLines[i].erase(std::remove(coeffsLines[i].begin(), coeffsLines[i].end(), ']'), coeffsLines[i].end());

		std::string segment;
		std::stringstream ss(coeffsLines[i]);
		while (std::getline(ss, segment, ',')) {
			coeffs[i].push_back(std::stod(segment));
		}

		patternNames[i] = doc.GetCell<std::string>("name", allID[i]);
	}
}

void SensorProcessing() {
	std::uniform_int_distribution<> countPatterns(0, allID.size() - 1);//рандомайзер в диапазоне от 0 до количества паттернов
	std::uniform_int_distribution<> diff(10000, 60000); //рандомайзер от 10 секунд до минуты

	long tickCounts[DEFAULT_COUNT_OF_SENSORS];//массив тиков для простоя

	int delays[DEFAULT_COUNT_OF_SENSORS];//массив времен для простоя

	std::vector<double> coeffsForSensors[DEFAULT_COUNT_OF_SENSORS];//массив массивов точек

	for (int i = 0; i < DEFAULT_COUNT_OF_SENSORS; i++) { //заполняем данные  для каждого 
		tickCounts[i] = 0;
		sensorIndex[i] = 0;

		int idPattern = countPatterns(gen);
		coeffsForSensors[i] = coeffs[idPattern];
		{
			std::lock_guard<std::mutex> lock(data_mtx);
			module.sensorsPatternName[i] = patternNames[idPattern];
		}
		delays[i] = diff(gen);
	}

	while (running) {
		for (int i = 0; i < DEFAULT_COUNT_OF_SENSORS; i++) {
			if (tickCounts[i] == 0)
				tickCounts[i] = GetTickCount64();

			if (GetTickCount64() < tickCounts[i] + delays[i]) {//простой
				if (sensorIndex[i] < 10) {
					{
						std::lock_guard<std::mutex> lock(data_mtx);
						module.sensors[i][sensorIndex[i]] = DEFAULT_POINT;
					}
					sensorIndex[i]++;
				}
				continue;
			}

			if (sensorIndex[i] >= 10)
				continue;

			if (!coeffsForSensors[i].empty()) {
				std::lock_guard<std::mutex> lock(data_mtx);
				module.sensors[i][sensorIndex[i]] = coeffsForSensors[i].front();
				coeffsForSensors[i].erase(coeffsForSensors[i].begin());
				sensorIndex[i]++;
			}
			else if (coeffsForSensors[i].empty()) {
				delays[i] = diff(gen);
				int idPattern = countPatterns(gen);
				coeffsForSensors[i] = coeffs[idPattern];
				{
					std::lock_guard<std::mutex> lock(data_mtx);
					module.sensorsPatternName[i] = patternNames[idPattern];
				}
			}
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
}

void ModuleSender() {


	while (running) {

		Module snapshot = getSnapshot();
		for (int i = 0; i < 10; i++) {
			std::string allSensors = "";
			for (int j = 0; j < 32; j++) {
				allSensors += "AIN" + std::to_string(j + 1) + "=";
				allSensors += std::to_string((int)(snapshot.sensors[j][i] / 0.001)) + "i,";
			}
			allSensors.pop_back();
			std::cout << allSensors << std::endl;

		}
		
		for (int i = 0; i < 32; i++) {
			{
				std::lock_guard<std::mutex> lock(data_mtx);
				sensorIndex[i] = 0;
			}
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(1000));
	}
}


int StartSimulation() {

	std::vector<std::string>moduleNames;
	std::ifstream file(MODULES_NAMES_PATH);
	if (file.is_open()) {
		std::string line;
		while (std::getline(file, line)) {
			if (!line.empty()) {
				moduleNames.push_back(line); // Добавляем строку в вектор
			}
		}
		file.close();
	}

	module.id = moduleNames[0];

	allID = doc.GetRowNames();

	FillCoeffs();

	sensorsThread = std::thread(SensorProcessing);

	moduleThread = std::thread(ModuleSender);
	
	return 0;
}


int main(int argc, char* argv[])
{
	srand(time(NULL));

	StartSimulation();

	QApplication a(argc, argv);//выделение области под qt

	QMainWindow window;//выделение окна
	QScrollArea* scrollArea = new QScrollArea();//контейнер для пролистывания
	QWidget* centralWidget = new QWidget();//виджет - базовый контейнер элементов qt

	QVBoxLayout* layout = new QVBoxLayout(centralWidget);//расположение графиков

	std::vector<std::vector<QLineSeries*>> chartsSeries(8);//серии данных
	layout->setSpacing(5);
	layout->setContentsMargins(5, 5, 5, 5);

	for (int chartIndex = 0; chartIndex < 8; chartIndex++) {
		QChart* chart = new QChart();//создаем чарт (отображает серии данных)

		//создаем кастомные оси для графика
		QValueAxis* axisX = new QValueAxis;
		QValueAxis* axisY = new QValueAxis;
		//дефолтные значения длины/ширины
		axisX->setRange(0, 1000);
		axisY->setRange(0, 20);
		//добавляем оси к чарту (отображает серии данных)
		chart->addAxis(axisX, Qt::AlignBottom);
		chart->addAxis(axisY, Qt::AlignLeft);

		for (int i = 0; i < 4; i++) {
			int sensorIndex = chartIndex * 4 + i;

			QLineSeries* series = new QLineSeries();//создаем линейную серию данных
			series->setName(QString("AIN%1").arg(sensorIndex+1));//задаем ему заголовок
			chart->addSeries(series);//добавляем серию

			series->attachAxis(axisX);//добавляем оси
			series->attachAxis(axisY);


			chartsSeries[chartIndex].push_back(series);//добавляем серии данных в массив
		}


		QChartView* view = new QChartView(chart);//создаем отображение чарта
		view->setMinimumHeight(250);

		layout->addWidget(view);//добавляем отображение в общий лайаут
		view->setRenderHint(QPainter::Antialiasing);
	}

	scrollArea->setWidget(centralWidget);//установка виджета в скролл
	scrollArea->setWidgetResizable(true);

	window.setCentralWidget(scrollArea);



	window.resize(1200, 600);
	window.show();


	QTimer* timer = new QTimer(&window); //таймер который выполняется бесконечно в течение жизни gui

	QObject::connect(timer, &QTimer::timeout, [&]() {//подключаем его с помощью лямбда функции, [&]() - захватывает все нужные переменные по ссылке
		static int x = 0;

		Module snapshot = getSnapshot();//получаем модуль

		for (int k = 0; k < 10; k++) {
			int currentX = x++;
			for (int chartIndex = 0; chartIndex < 8; chartIndex++) {
				for (int i = 0; i < 4; i++) {

					int sensorIndex = chartIndex * 4 + i;
					double value = snapshot.sensors[sensorIndex][k]; //???
					chartsSeries[chartIndex][i]->append(currentX, value);//устанавливаем новое значение
					QString newName = QString("AIN%1 - %2")
						.arg(sensorIndex + 1)
						.arg(snapshot.sensorsPatternName[sensorIndex]);


					if (chartsSeries[chartIndex][i]->name() != newName)
						chartsSeries[chartIndex][i]->setName(newName);

					if (chartsSeries[chartIndex][i]->count() > 1000)//если выходит за границы поля
						chartsSeries[chartIndex][i]->chart()->axisX()->setRange(x - 1000, x);//при условии прокручивает ленту графика вперед
				}
			}
		}
	});
	timer->start(1000);

	QObject::connect(&a, &QApplication::aboutToQuit, [&]() { //при выключении gui активируется
		running = false;
		delete[] coeffs;
		delete[] patternNames;
	});

	int result = a.exec();//старт работы
	
	if (moduleThread.joinable())
		moduleThread.join();

	if (sensorsThread.joinable())
		sensorsThread.join();

	return result;
}

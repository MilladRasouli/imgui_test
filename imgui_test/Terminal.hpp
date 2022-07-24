#pragma once
#include <Serial.hpp>
#include <atomic>
#include <thread>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <functional>

class Terminal {
	using bool_cb = void(bool);
	enum status {
		opening=1,
		closing,
		sending,
		send_in_period,
		receiving,
		quit
	};
	struct settings
	{
		int com_{ 0 };
		int bud{ 9600 };
		char *mod;
		Serial::intervals time{};
		int flow{};

		//options
		int timeout_peri{100};
		char* sending_msg;
	};
	std::mutex mux_{};
	std::condition_variable hanging_on;
	bool is_open_{};
	//std::atomic<bool> loop{ true };
	//bool loop{true};
	status status_{status::closing};
	std::unique_ptr<Serial> ser;
	std::function<bool_cb> open_cb_;
	std::function<bool_cb> send_cb_;
	settings set;
	std::thread th_{};

	auto switch_()->void {
		while (true)
		{
			std::unique_lock<std::mutex> lck{ mux_ };
			//hanging_on.wait(lck);
			if (status_ == status::send_in_period) {
				hanging_on.wait_for(lck, std::chrono::milliseconds(set.timeout_peri), []() {return false; });
			}
			else {
				hanging_on.wait(lck);
			}

			if (status_ == status::quit){break;}

			switch (status_)
			{
			case status::closing:
				if (is_open_ == true)
				{
					ser->CloseComport();
					is_open_ = false;// com port is closed
					open_cb_(false);
				}
				break;
			case status::opening:
				if (is_open_ == false)
				{
					ser.reset(new Serial(set.com_));
					if (!ser->OpenComport(set.bud, set.mod, set.flow, set.time))
					{
						is_open_ = true;//com port in opened
						open_cb_(true);
					}
				}
				break;
			case status::sending:
				if (is_open_ == true)
				{
					ser->SendBuf(set.sending_msg, strlen(set.sending_msg));
					send_cb_(true);
				}
				break;
			case status::send_in_period:
				if (is_open_ == true)
				{
					ser->SendBuf(set.sending_msg, strlen(set.sending_msg));
					send_cb_(true);
				}
				break;
			case status::receiving:
				break;
			}
		}
	}

public:

	~Terminal() {
		status_ = status::quit;
		hanging_on.notify_one();
		th_.join();
		//this->close();
	}
	Terminal() {
		std::thread th{ [this]() {switch_(); } };
		th_.swap(th);
	}
	auto open(int com,int bud,char* mod,int flow, Serial::intervals time) -> void {
		set.com_ = com;
		set.bud = bud;
		set.mod = mod;
		set.time = time;
		set.flow = flow;
		status_ = status::opening;
		hanging_on.notify_all();

	}
	auto close() -> void {
		status_ = status::closing;
		hanging_on.notify_one();
	}
	auto Send(const char* msg) -> void {

		set.sending_msg = (char *)msg; // load msg for sending
		status_ = status::sending;
		hanging_on.notify_one();
	}
	auto Send_in_period(const char* msg,int period) -> void {
		set.sending_msg = (char*)msg; // load msg for 
		set.timeout_peri = period;
		status_ = status::send_in_period;
		hanging_on.notify_one();
	}

	void on_open(std::function<void(bool)> cb) { open_cb_ = cb; }
	void on_send(std::function<void(bool)> cb) { send_cb_ = cb; }
};
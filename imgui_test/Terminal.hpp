#pragma once
#include <Serial.hpp>
#include <atomic>
#include <thread>
#include <condition_variable>
#include <memory>
#include <mutex>

class Terminal {
	using bool_cb = void(__stdcall*)(bool);
	enum status {
		opening,
		closing,
		sending,
		send_in_period,
		receiving
	};
	struct settings
	{
		int com_{ 0 };
		int bud{ 9600 };
		char *mod;
		Serial::intervals time{};
		int flow{};

		//options
		int timeout_peri{0};
		char* sending_msg;
	};
	std::mutex mux_{};
	bool_cb open_cb_ = nullptr;
	bool_cb send_cb_ = nullptr;
	bool is_open_{};
	std::atomic<bool> loop{true};
	std::atomic<status> status_{status::closing};
	std::condition_variable hanging_on;
	std::unique_ptr<Serial> ser;
	settings set;
	std::thread th_{};
public:

	~Terminal() {
		loop.store(false);
		th_.join();
		this->close();
	}
	Terminal() {
		std::thread th{ [this]() {
			while (loop.load())
			{
				std::unique_lock<std::mutex> lck{ mux_ };
				if (status_ == status::send_in_period) {
					hanging_on.wait_for(lck, std::chrono::milliseconds(set.timeout_peri), []() {return false; });
				}
				else {
					hanging_on.wait(lck);
				}

				switch (status_)
				{
				case status::closing:
					if (is_open_ == true)
					{
						ser->CloseComport();
						is_open_=false;// com port is closed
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
		}};

		th_.swap(th);
	}
	auto open(int com,int bud,char* mod,int flow, Serial::intervals time) -> void {
		set.com_ = com;
		set.bud = bud;
		set.mod = mod;
		set.time = time;
		set.flow = flow;
		status_ = status::opening;
		hanging_on.notify_one();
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
	auto Send_in_period(char* msg) -> void {
		set.sending_msg = msg; // load msg for 
		status_ = status::send_in_period;
		hanging_on.notify_one();
	}
	auto on_send(bool_cb&& cb)->void {
		send_cb_ = std::move(cb);
	}
	auto on_open(bool_cb&& cb) -> void {
		open_cb_ = std::move(cb);
	}
};
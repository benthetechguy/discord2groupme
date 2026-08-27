/* discord2groupme: Discord bot that forwards messages to GroupMe
 * Copyright 2026 Ben Westover <me@benthetechguy.net>
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation, either version 3 of the License, or (at your option)
 * any later version. This program is distributed in the hope that it will be
 * useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General
 * Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program. If not, see <https://www.gnu.org/licenses/>.
 */

#include <dpp/dpp.h>
#include <fstream>

int main() {
    // Load JSON files for config
    std::ifstream file = std::ifstream("config.json");
    if (file.fail()) {
        std::cerr << "Failed to open config file \"config.json\": " << strerror(errno) << std::endl;
        return 1;
    }
    nlohmann::json config = nlohmann::json::parse(file);
    file.close();

    // Start bot and read messages
    dpp::cluster bot(config["discord_bot_token"], dpp::i_default_intents | dpp::i_message_content);
    bot.on_message_create([&bot, &config](const dpp::message_create_t& event) {
        // Collect message info
        const nlohmann::json post_data = {
            {"bot_id", config["groupme_bot_id"]},
            {"text", std::format("Message from Discord user {}:\n\n{}", event.msg.author.global_name + event.msg.content)}
        };

        // Process attachments
        std::vector<nlohmann::json> attachment_msgs;
        if (!event.msg.attachments.empty()) {
            for (auto& attachment : event.msg.attachments) {
                // Upload file to GroupMe
                std::string url;
                if (attachment.content_type == "image/jpeg" || attachment.content_type == "image/png") {
                    // Use image service
                    bot.request(
                        "https://image.groupme.com/pictures?url=" + dpp::utility::url_encode(attachment.url),
                        dpp::m_post,
                        [&url](const dpp::http_request_completion_t& result) {
                            if (result.status == 200) {
                                url = nlohmann::json::parse(result.body)["url"];
                            } else {
                                std::cout << "File failed to upload with error " << result.status << ": " << result.body << std::endl;
                            }
                        },
                        "",
                        "image/jpeg",
                        {
                            {"X-Access-Token", config["groupme_access_token"]},
                        }
                    );

                    // Construct message
                    if (!url.empty()) {
                        attachment_msgs.push_back({
                            {"bot_id", config["groupme_bot_id"]},
                            {"text", ""},
                            {"attachments", nlohmann::json::array({
                                nlohmann::json::object({
                                    {"type", "image"},
                                    {"url", url}
                                })
                            })}
                        });
                    }
                } else if (attachment.size > 50000000) {
                    std::cout << "INFO: File larger than 50MB max of GroupMe, not uploading...\n";
                } else {
                    // Use file service
                    attachment.download([&bot, &config, &url, &attachment](const dpp::http_request_completion_t& attachment_file) {
                        bot.request(
                            // TODO figure out multi group
                            std::format("https://file.groupme.com/v1/{}/files?name={}", config["group_id"].get<std::string>(), attachment.filename),
                            dpp::m_post,
                            [&bot, &url](const dpp::http_request_completion_t& result) {
                                if (result.status == 201) {
                                    bot.request(
                                        nlohmann::json::parse(result.body)["status_url"],
                                        dpp::m_get,
                                        [&url](const dpp::http_request_completion_t& result) {
                                            url = nlohmann::json::parse(result.body)["file_id"];
                                        }
                                    );
                                } else {
                                    std::cout << "File failed to upload with error " << result.status << ": " << result.body << std::endl;
                                }
                            },
                            attachment_file.body,
                            "application/json",
                            {
                                {"Host", "file.groupme.com"},
                                {"Accept-Encoding", "gzip, deflate"},
                                {"Connection", "close"},
                                {"X-Access-Token", config["groupme_access_token"]},
                            }
                        );
                    });

                    // Construct message
                    if (!url.empty()) {
                        attachment_msgs.push_back({
                            {"bot_id", config["groupme_bot_id"]},
                            {"text", ""},
                            {"attachments", nlohmann::json::array({
                                nlohmann::json::object({
                                    {"type", "file"},
                                    {"file_id", url}
                                })
                            })}
                        });
                    }
                }
            }
        }

        // Send the message in GroupMe
        bot.request(
            "https://api.groupme.com/v3/bots/post",
            dpp::m_post,
            [](const dpp::http_request_completion_t&) {}, // empty callback
            post_data,
            "application/json"
        );

        // Send any attachment messages separately
        for (auto& msg : attachment_msgs) {
            bot.request(
                "https://api.groupme.com/v3/bots/post",
                dpp::m_post,
                [](const dpp::http_request_completion_t&) {}, // empty callback
                msg,
                "application/json"
            );
        }
    });

    bot.start(dpp::st_wait);
    return 0;
}

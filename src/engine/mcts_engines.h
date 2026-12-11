#ifndef MCTS_ENGINES_H
#define MCTS_ENGINES_H

#include <iomanip>
#include <sstream>
#include "uct.h"
#include "move_evaluation.h"
#include "progressive_widening.h"
#include "backpropagation.h"
#include "selection_policy.h"
#include "rollout_policy.h"
#include "mcts_solver.h"

inline constexpr int default_mcts_rollout_max_actions = 200;

struct mcts_observer
{
    std::size_t conclusive = 0, inconclusive = 0, terminal = 0;
    std::string output;
    void reset() { *this = {}; }

    template<class Node, class Result>
    void watch(const event::iteration_completed<Node, Result> &ev)
    {
        if(!ev.reward) return;
        const auto &data = ev.reward->data;
        if(data.end == rollout_details::termination::ACTION_LIMIT) ++inconclusive;
        else if(data.num_actions == 0) ++terminal;
        else ++conclusive;
    }

    template<class Node>
    void watch(const event::bestmove_selected<Node> &ev)
    {
        const double seconds = std::chrono::duration<double>(ev.duration).count();
        std::ostringstream text;
        text << std::setprecision(17)
             << "mcts_stats elapsed_seconds=" << seconds
             << " iterations=" << ev.iteration
             << " ips=" << (seconds > 0 ? ev.iteration / seconds : 0)
             << " conclusive_rollouts=" << conclusive
             << " inconclusive_rollouts=" << inconclusive
             << " terminal_tree_evaluations=" << terminal;
        if(ev.selected_ceiling)
        {
            std::vector<float> scores;
            for(auto *node = ev.selected_ceiling; node->get_parent(); node = node->get_parent())
            {
                const auto &info = node->get_info();
                if(info.visits) scores.push_back(info.sum_reward / info.visits);
            }
            std::reverse(scores.begin(), scores.end());
            double average = 0;
            for(float score : scores) average += score;
            if(!scores.empty()) average /= scores.size();
            text << "\nmcts_score average=" << average << " detailed=";
            for(std::size_t i = 0; i < scores.size(); ++i)
            {
                if(i) text << ':';
                text << scores[i];
            }
        }
        output = text.str();
    }
    std::string report() const { return output; }
};

using rollout_mcts_engine = basic_mcts_engine<
    uct_tree_policy<>,
    rollout_default_policy,
    sum_backpropagation,
    most_visited_selection,
    mcts_observer
>;
using zero_mcts_engine = basic_mcts_engine<
    uct_tree_policy<>,
    zero_default_policy,
    sum_backpropagation,
    most_visited_selection,
    mcts_observer
>;
using zero_capture_mcts_engine = basic_mcts_engine<
    uct_tree_policy<scored_HC_ordering>,
    zero_default_policy,
    sum_backpropagation,
    most_visited_selection,
    mcts_observer
>;
using zero_capture_pw_mcts_engine = basic_mcts_engine<
    progressive_widening_tree_policy<scored_HC_ordering>,
    zero_default_policy,
    sum_backpropagation,
    most_visited_selection,
    mcts_observer
>;
using weighted_rollout_mcts_engine = basic_mcts_engine<
    uct_tree_policy<>,
    weighted_rollout_default_policy,
    sum_backpropagation,
    most_visited_selection,
    mcts_observer
>;

class mcts_engine final : public rollout_mcts_engine
{
public:
    mcts_engine(std::unique_ptr<io_handler> io,
                std::optional<std::uint32_t> seed = std::nullopt,
                int max_actions = default_mcts_rollout_max_actions)
        : rollout_mcts_engine(
            rollout_default_policy{random_action_selection{}, rollout_cutoff_evaluation{},
                static_cast<std::size_t>(std::max(0, max_actions)), seed},
            uct_tree_policy<>{seed}, {}, {}, {}, std::move(io)) {}
};

class zero_engine final : public zero_mcts_engine
{
public:
    zero_engine(std::unique_ptr<io_handler> io,
                std::optional<std::uint32_t> seed = std::nullopt,
                int = default_mcts_rollout_max_actions)
        : zero_mcts_engine({}, uct_tree_policy<>{seed}, {}, {}, {}, std::move(io)) {}
};

class zero_capture_engine final : public zero_capture_mcts_engine
{
public:
    zero_capture_engine(std::unique_ptr<io_handler> io,
                        std::optional<std::uint32_t> seed = std::nullopt,
                        int = default_mcts_rollout_max_actions)
        : zero_capture_mcts_engine(
            {}, uct_tree_policy<scored_HC_ordering>{seed,
                [](const HC_info &info, std::stop_token stop) {
                    return move_evaluator(info, capture_weights).build_score_table(stop);
                }},
            {}, {}, {}, std::move(io)) {}
};

class zero_capture_check_pw_engine final : public zero_capture_pw_mcts_engine
{
public:
    zero_capture_check_pw_engine(std::unique_ptr<io_handler> io,
        std::optional<std::uint32_t> seed = std::nullopt,
        double widening_constant = default_progressive_widening_constant,
        double widening_alpha = default_progressive_widening_alpha)
        : zero_capture_pw_mcts_engine(
            {}, progressive_widening_tree_policy<scored_HC_ordering>{
                seed, widening_constant, widening_alpha,
                [](const HC_info &info, std::stop_token stop) {
                    return move_evaluator(info, capture_check_weights).build_score_table(stop);
                }},
            {}, {}, {}, std::move(io)) {}
};

class mvvlva_engine final : public zero_capture_pw_mcts_engine
{
public:
    mvvlva_engine(std::unique_ptr<io_handler> io,
        std::optional<std::uint32_t> seed = std::nullopt,
        double widening_constant = default_progressive_widening_constant,
        double widening_alpha = default_progressive_widening_alpha,
        HC_build_options options = {})
        : zero_capture_pw_mcts_engine(
            {}, progressive_widening_tree_policy<scored_HC_ordering>{
                seed, widening_constant, widening_alpha,
                [](const HC_info &info, std::stop_token stop) {
                    return move_evaluator(info, capture_check_weights,
                        capture_ordering::mvvlva).build_score_table(stop);
                }, {}, options},
            {}, {}, {}, std::move(io)) {}
};

template<capture_ordering Captures>
std::optional<move_score_table> build_exposure_score_table(const HC_info &info, std::stop_token stop)
{
    return move_evaluator(info, capture_check_weights, Captures).build_score_table(stop);
}

class mvvlva_exposure_engine final : public zero_capture_pw_mcts_engine
{
public:
    mvvlva_exposure_engine(std::unique_ptr<io_handler> io,
        std::optional<std::uint32_t> seed = std::nullopt,
        double widening_constant = default_progressive_widening_constant,
        double widening_alpha = default_progressive_widening_alpha,
        HC_build_options options = {},
        capture_ordering captures = capture_ordering::mvvlva_exposure)
        : zero_capture_pw_mcts_engine(
            {}, progressive_widening_tree_policy<scored_HC_ordering>{
                seed, widening_constant, widening_alpha,
                captures == capture_ordering::solid
                    ? build_exposure_score_table<capture_ordering::solid>
                    : build_exposure_score_table<capture_ordering::mvvlva_exposure>, {}, options},
            {}, {}, {}, std::move(io)) {}
};

struct mcts_solver_observer : mcts_observer
{
    using mcts_observer::watch;

    template<class Node>
    void watch(const event::bestmove_selected<Node> &ev)
    {
        mcts_observer::watch(ev);
        output += "\nmcts_solver root_outcome=";
        using enum mcts_proof;
        switch(mcts_solver_detail::proof_of(ev.root))
        {
        case UNKNOWN: output += "unknown"; break;
        case PROVEN_WHITE_WIN: output += "white_win"; break;
        case PROVEN_BLACK_WIN: output += "black_win"; break;
        case PROVEN_DRAW: output += "draw"; break;
        }
    }
};

template<class TP, class NumericalBackup>
using basic_zero_capture_pw_solver_engine = basic_mcts_engine<
    TP,
    zero_default_policy,
    basic_mcts_solver_backpropagation<NumericalBackup>,
    mcts_solver_selection,
    mcts_solver_observer
>;
using zero_capture_pw_solver_engine = basic_zero_capture_pw_solver_engine<
    mcts_solver_tree_policy<scored_HC_ordering>, sum_backpropagation>;

template<class TP, class NumericalBackup>
class basic_mvvlva_exposure_solver_engine final
    : public basic_zero_capture_pw_solver_engine<TP, NumericalBackup>
{
public:
    basic_mvvlva_exposure_solver_engine(
        std::unique_ptr<io_handler> io,
        std::optional<std::uint32_t> seed = std::nullopt,
        double widening_constant = default_progressive_widening_constant,
        double widening_alpha = default_progressive_widening_alpha,
        mcts_solver_search_options options = {})
        : basic_zero_capture_pw_solver_engine<TP, NumericalBackup>(
            {}, TP{
                seed, widening_constant, widening_alpha,
                build_exposure_score_table<capture_ordering::mvvlva_exposure>, {options}},
            {options.amaf}, {}, {}, std::move(io)) {}
};

using mvvlva_exposure_solver_engine = basic_mvvlva_exposure_solver_engine<
    mcts_solver_tree_policy<scored_HC_ordering>, sum_backpropagation>;
using mvvlva_exposure_solver_split_engine = basic_mvvlva_exposure_solver_engine<
    mcts_solver_completion_tree_policy<scored_HC_ordering>, split_backpropagation<>>;
using mvvlva_exposure_solver_puct_engine = basic_mvvlva_exposure_solver_engine<
    mcts_solver_tree_policy<puct_HC_ordering>, sum_backpropagation>;
using mvvlva_exposure_solver_split_puct_engine = basic_mvvlva_exposure_solver_engine<
    mcts_solver_completion_tree_policy<puct_HC_ordering>, split_backpropagation<>>;
using mvvlva_exposure_solver_softmax_engine = basic_mvvlva_exposure_solver_engine<
    mcts_solver_completion_tree_policy<scored_HC_ordering, mcts_solver_completion_data>,
    split_backpropagation<softmax_completion_reward>>;

class mcts_weighted_engine final : public weighted_rollout_mcts_engine
{
public:
    mcts_weighted_engine(
        std::unique_ptr<io_handler> io,
        std::optional<std::uint32_t> seed = std::nullopt,
        int max_actions = default_mcts_rollout_max_actions,
        float weight_temperature = default_rollout_temperature)
        : weighted_rollout_mcts_engine(
            weighted_rollout_default_policy{
                weighted_action_selection{
                    default_move_evaluation_weights, weight_temperature},
                rollout_cutoff_evaluation{},
                static_cast<std::size_t>(std::max(0, max_actions)), seed},
            uct_tree_policy<>{seed}, {}, {}, {}, std::move(io)) {}
};

static_assert(TreePolicy<uct_tree_policy<>, mcts_observer>);
static_assert(TreePolicy<uct_tree_policy<natural_HC_ordering>, mcts_observer>);
static_assert(TreePolicy<uct_tree_policy<scored_HC_ordering>, mcts_observer>);
static_assert(TreePolicy<progressive_widening_tree_policy<>, mcts_observer>);
static_assert(TreePolicy<progressive_widening_tree_policy<natural_HC_ordering>, mcts_observer>);
static_assert(TreePolicy<progressive_widening_tree_policy<scored_HC_ordering>, mcts_observer>);
static_assert(DefaultPolicy<rollout_default_policy, mcts_observer>);
static_assert(DefaultPolicy<weighted_rollout_default_policy, mcts_observer>);
static_assert(DefaultPolicy<zero_default_policy, mcts_observer>);

#endif

// Standalone BehaviorTree.CPP 4.9.1 integration check. No engine or KV3 dependency.
#include <behaviortree_cpp/bt_factory.h>
#include <iostream>

int main()
{
    BT::BehaviorTreeFactory factory;
    int count = 0;
    factory.registerSimpleAction("Count", [&](BT::TreeNode&) {
        ++count;
        return BT::NodeStatus::SUCCESS;
    });
    auto tree = factory.createTreeFromText(R"(
        <root BTCPP_format="4" main_tree_to_execute="Main">
          <BehaviorTree ID="Main">
            <Parallel success_count="2" failure_count="1">
              <Fallback><AlwaysFailure/><SubTree ID="Child"/></Fallback>
              <ForceSuccess><AlwaysFailure/></ForceSuccess>
            </Parallel>
          </BehaviorTree>
          <BehaviorTree ID="Child">
            <Sequence><AlwaysSuccess/><Repeat num_cycles="2"><Count/></Repeat></Sequence>
          </BehaviorTree>
        </root>)");
    const bool ok = tree.tickOnce() == BT::NodeStatus::SUCCESS && count == 2;
    std::cout << "status=" << (ok ? "PASS" : "FAIL") << " count=" << count << '\n';
    return ok ? 0 : 1;
}

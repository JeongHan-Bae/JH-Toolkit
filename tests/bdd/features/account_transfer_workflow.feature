Feature: Two accounts transfer value without losing funds

  Scenario Outline: A transfer commits or leaves both accounts unchanged
    Given accounts with balances <source> and <destination>
    When amount <amount> is transferred
    Then the transfer result is <accepted>
    And the balances are <source_after> and <destination_after>
    And the total balance is conserved

    Examples:
      | source | destination | amount | accepted | source_after | destination_after |
      | 100    | 200         | 50     | true     | 50           | 250               |
      | 300    | 100         | 75     | true     | 225          | 175               |
      | 20     | 200         | 50     | false    | 20           | 200               |
      | 100    | 200         | 0      | false    | 100          | 200               |
      | 100    | 200         | -1     | false    | 100          | 200               |
      | 100    | 200         | 100    | true     | 0            | 300               |
      | 1      | max-1       | 1      | true     | 0            | max               |
      | 100    | max         | 1      | false    | 100          | max               |

  Scenario Outline: Opposite transfers through shared accounts resolve contention
    Given accounts with balances <source> and <destination>
    When these transfers are attempted concurrently
      | from        | to          | amount    |
      | source      | destination | <forward> |
      | destination | source      | <reverse> |
    Then the first reverse attempt reports contention
    And both concurrent transfers succeed after contention
    And the balances are <source_after> and <destination_after>
    And the total balance is conserved

    Examples:
      | source | destination | forward | reverse | source_after | destination_after |
      | 100    | 200         | 50      | 80      | 130          | 170               |
      | 100    | 200         | 90      | 10      | 20           | 280               |
      | 100    | 0           | 50      | 30      | 80           | 20                |
